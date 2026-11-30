#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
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
    };

    std::string readValue(const std::filesystem::path &path)
    {
        std::ifstream file(path);
        std::string value;
        std::getline(file, value);
        return value;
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

}

int main()
{
    std::vector<UsbDevice> devices;

    while (true)
    {
        devices = scanUsbDevices();

        std::cout << "Connected USB storage devices (" << devices.size() << "):\n";
        for (const auto &device : devices)
        {
            std::cout << "  " << device.name << " [" << device.vendorId << ":"
                      << device.productId << "]";
            if (!device.product.empty())
            {
                std::cout << " " << device.product;
            }
            std::cout << '\n';
        }
        std::cout << std::flush;

        std::this_thread::sleep_for(std::chrono::seconds(5));
    }
}
