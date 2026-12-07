# Slackjaw

Slackjaw 是面向 KDE Wayland 的选区翻译工具。选中文字后按 `Alt+Shift+E`，即可在窗口里查看原文。已保存 DeepSeek API Key 时，快捷键会自动翻译。

## 安装依赖

需要支持 C++17 的编译器、CMake 3.21 或更新版本，以及 Qt 6.4 或更新版本的 Widgets、D-Bus 和 Network 开发包。下列命令也会安装 Qt 的 Wayland 支持和用于注册全局快捷键的 KDE Portal。

### Fedora（dnf）

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtwayland xdg-desktop-portal xdg-desktop-portal-kde
```

### Ubuntu / Debian（apt）

```bash
sudo apt install g++ cmake ninja-build qt6-base-dev qt6-wayland xdg-desktop-portal xdg-desktop-portal-kde
```

### Arch Linux（pacman）

```bash
sudo pacman -S --needed gcc cmake ninja qt6-base qt6-wayland xdg-desktop-portal xdg-desktop-portal-kde
```

## 构建

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/slackjaw --once
```

## 安装与运行

```bash
cmake --install build --prefix "$HOME/.local"
```

安装后，从桌面菜单启动 Slackjaw 并按系统提示授权全局快捷键。快捷键依赖桌面提供的 `GlobalShortcuts` Portal。也可以通过系统自定义快捷键运行 `slackjaw --once`，单次模式直接打开选区窗口。

- `slackjaw --silent` 在后台注册快捷键，按下快捷键时才打开窗口。
- `slackjaw --debug` 输出诊断。
- `Esc` 隐藏窗口，`Ctrl+Q` 退出程序。

## DeepSeek 翻译

点击「翻译」并输入自己的 DeepSeek API Key。目标语言可选简体中文或英语。

选区会在翻译时发送至 DeepSeek 官方 API，使用 `deepseek-flash`。API Key 以明文保存在 `${XDG_CONFIG_HOME:-$HOME/.config}/com.timeofmei.slackjaw/deepseek-api-key`。退出 Slackjaw 后删除该文件即可清除已保存的 Key。
