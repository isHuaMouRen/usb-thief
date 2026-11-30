# USB Thief

适用于Linux系统的USB储存设备自动窃取器。在程序运行时插入并挂载一个新的USB储存设备时，如果在十秒内没有输入 `N` 拒绝窃取的话，该程序会自动窃取储存设备内的所有文件至 `程序运行目录/stolen_files/日期` 下

你可以在本程序同一目录下创建过滤器文件 `filter` ，只窃取指定文件后缀，示例

```plaintxt
.mp4
.docx
```

|文件|状态|
|-|-|
| `video.mp4` |被窃取|
| `text.txt` |跳过|
| `important.docx` |被窃取|
