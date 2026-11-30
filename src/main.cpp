#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
    struct UsbDevice
    {
        std::string name;
        std::string vendorId;
        std::string productId;
        std::string product;
        std::vector<std::string> mountPoints;
    };

    std::string decodeMountField(const std::string &field)
    {
        std::string decoded;
        for (std::size_t i = 0; i < field.size(); ++i)
        {
            if (field.compare(i, 4, "\\040") == 0)
            {
                decoded += ' ';
                i += 3;
            }
            else if (field.compare(i, 4, "\\011") == 0)
            {
                decoded += '\t';
                i += 3;
            }
            else if (field.compare(i, 4, "\\012") == 0)
            {
                decoded += '\n';
                i += 3;
            }
            else if (field.compare(i, 4, "\\134") == 0)
            {
                decoded += '\\';
                i += 3;
            }
            else
            {
                decoded += field[i];
            }
        }
        return decoded;
    }

    std::string readValue(const std::filesystem::path &path)
    {
        std::ifstream file(path);
        std::string value;
        std::getline(file, value);
        return value;
    }

    bool wasMounted(const UsbDevice &device, const std::vector<UsbDevice> &previousDevices)
    {
        for (const auto &previousDevice : previousDevices)
        {
            if (device.name == previousDevice.name &&
                device.vendorId == previousDevice.vendorId &&
                device.productId == previousDevice.productId)
            {
                return !previousDevice.mountPoints.empty();
            }
        }
        return false;
    }

    bool isMassStorageDevice(
        const std::filesystem::path &devicePath,
        const std::string &deviceName,
        const std::vector<std::filesystem::directory_entry> &entries)
    {
        const auto deviceClassPath = devicePath / "bDeviceClass";
        if (std::filesystem::exists(deviceClassPath) && readValue(deviceClassPath) == "08")
        {
            return true;
        }

        const auto interfacePrefix = deviceName + ":";
        for (const auto &entry : entries)
        {
            const auto interfaceName = entry.path().filename().string();
            if (interfaceName.rfind(interfacePrefix, 0) != 0)
            {
                continue;
            }

            const auto interfaceClassPath = entry.path() / "bInterfaceClass";
            if (std::filesystem::exists(interfaceClassPath) &&
                readValue(interfaceClassPath) == "08")
            {
                return true;
            }
        }

        return false;
    }

    std::vector<UsbDevice> scanUsbDevices()
    {
        const std::filesystem::path devicesPath{"/sys/bus/usb/devices"};
        std::vector<UsbDevice> devices;
        std::vector<std::filesystem::directory_entry> entries;

        for (const auto &entry : std::filesystem::directory_iterator(devicesPath))
        {
            entries.push_back(entry);
        }

        for (const auto &entry : entries)
        {
            const auto name = entry.path().filename().string();
            if (name.find(':') != std::string::npos || name.rfind("usb", 0) == 0)
            {
                continue;
            }

            const auto vendorPath = entry.path() / "idVendor";
            const auto productIdPath = entry.path() / "idProduct";
            if (!std::filesystem::exists(vendorPath) ||
                !std::filesystem::exists(productIdPath))
            {
                continue;
            }

            if (!isMassStorageDevice(entry.path(), name, entries))
            {
                continue;
            }

            const auto productPath = entry.path() / "product";
            devices.push_back({name,
                               readValue(vendorPath),
                               readValue(productIdPath),
                               std::filesystem::exists(productPath) ? readValue(productPath) : ""});
        }

        return devices;
    }

    void addMountPoints(std::vector<UsbDevice> &devices)
    {
        std::ifstream mountsFile("/proc/self/mounts");
        if (!mountsFile)
        {
            throw std::runtime_error("Unable to read /proc/self/mounts");
        }

        std::string line;
        while (std::getline(mountsFile, line))
        {
            std::istringstream mount(line);
            std::string source;
            std::string mountPoint;
            if (!(mount >> source >> mountPoint))
            {
                continue;
            }

            std::error_code error;
            const auto deviceNode = std::filesystem::canonical(source, error);
            if (error)
            {
                continue;
            }

            const auto sysfsDevicePath = std::filesystem::canonical(
                std::filesystem::path("/sys/class/block") /
                    deviceNode.filename(),
                error);
            if (error)
            {
                continue;
            }

            for (auto &device : devices)
            {
                for (const auto &component : sysfsDevicePath)
                {
                    if (component.string() == device.name)
                    {
                        device.mountPoints.push_back(decodeMountField(mountPoint));
                        break;
                    }
                }
            }
        }
    }

}

int main()
{
    std::vector<UsbDevice> devices;
    std::vector<UsbDevice> previousDevices;
    bool hasPreviousScan = false;

    while (true)
    {
        devices = scanUsbDevices();
        addMountPoints(devices);

        std::cout << "Connected USB storage devices (" << devices.size() << "):\n";
        for (const auto &device : devices)
        {
            const bool isNew = hasPreviousScan &&
                               !device.mountPoints.empty() &&
                               !wasMounted(device, previousDevices);
            std::cout << "  " << (isNew ? "(new) " : "")
                      << device.name << " [" << device.vendorId << ":"
                      << device.productId << "]";
            if (!device.product.empty())
            {
                std::cout << " " << device.product;
            }
            if (device.mountPoints.empty())
            {
                std::cout << " (not mounted)";
            }
            else
            {
                std::cout << " mounted at:";
                for (const auto &mountPoint : device.mountPoints)
                {
                    std::cout << " " << mountPoint;
                }
            }
            std::cout << '\n';
        }
        std::cout << std::flush;

        previousDevices = devices;
        hasPreviousScan = true;
        std::this_thread::sleep_for(std::chrono::seconds(5));
    }
}
