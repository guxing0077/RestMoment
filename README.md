# RestMoment（C++ / Win32）

Windows 休息提醒工具（C++ / Win32 原生）。

## 环境要求

- [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/zh-hans/downloads/)（勾选「使用 C++ 的桌面开发」）或完整 VS
- 打安装包：[Inno Setup 6](https://jrsoftware.org/isinfo.php)

## 开发构建

在「x64 Native Tools Command Prompt」或已加载 VS 环境的终端中：

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\RestMoment.exe
```

也可直接运行 `publish.bat`（编译 + 打包）。

## 发布安装包

双击 `publish.bat`，生成：

| 产物 | 说明 |
|------|------|
| `publish\` | 解压即用的程序目录 |
| `dist\RestMoment-Setup.exe` | 安装包 |

安装到：`%LocalAppData%\Programs\RestMoment`（免管理员）  
用户数据：`%LocalAppData%\RestMoment`

## 命令行

- `--minimized` / `--autostart`：启动后进托盘
- `--uninstall`：卸载向导

## 🌐 在线工具

如果这个项目对你有帮助，也可以看看我的在线工具站：

👉 [OTool - 在线工具箱](https://www.otool.net.cn)

提供 JSON 格式化、MD5、网速测试、HTTP 调试、文本处理等实用在线工具。
