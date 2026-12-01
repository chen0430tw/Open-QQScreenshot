# Open-QQScreenshot

QQ截图独立版：不用启动 QQ，直接运行 QQ NT 自带的截图工具。

QQ 的截图程序 `QQScreenshot.exe` 启动后会先通过 IPC 连接 QQ 主进程，等 QQ 发出截图命令才开始截图，所以平时没法单独使用。本项目用一个代理 DLL 替掉这层 IPC，让它一启动就直接进入截图。

> 本仓库只包含自己写的源码，**不包含任何腾讯的文件**。QQ 截图的程序和资源需要从你自己安装的 QQ 里复制。

## 原理

`QQScreenshot.exe` 从 `Camera.dll` 导入 4 个函数，本项目做了两件事：

1. **`OpenCa.dll`**（[src/opencam.c](src/opencam.c)）：代理 `Camera.dll`。
   - 其中 3 个导出通过 [src/opencam.def](src/opencam.def) 原样转发给 `Camera.dll`。
   - `IPCService::Init` 被替换：在 `IPCService` 里放一个假的 IPC 对象，再用定时器调用 `IPCService::DoCapture()`，相当于模拟 QQ 发来的截图命令。
   - 截图完成（`onScreenShotComplete`）或取消（`onScreenShotCancel`）后，程序自动退出。
2. **`OpenQQScreenshot.exe`**（由 [src/patch_exe.py](src/patch_exe.py) 生成）：复制一份 `QQScreenshot.exe`，只把导入表里的 `Camera.dll` 改成 `OpenCa.dll`。两个名字长度相同，所以只改这几个字节。改完后原有的数字签名会失效，脚本会把签名一并去掉。

原版的 `QQScreenshot.exe` 和 `Camera.dll` 都不会被修改。

## 准备文件

在 QQ NT 的安装目录里找到 `QQScreenShot` 文件夹，例如：

```
C:\Program Files\Tencent\QQNT\versions\<版本号>\resources\app\QQScreenShot\
```

把里面的所有内容复制到本仓库根目录，复制完的结构如下：

```
Open-QQScreenshot/
├─ BinRelease-x64/          ← 从 QQ 复制（QQScreenshot.exe、Camera.dll 及其依赖 DLL）
├─ Config.rdb               ← 从 QQ 复制
├─ Default.rdb              ← 从 QQ 复制
├─ QQScreenShot.rdb         ← 从 QQ 复制
├─ QQScreenShot.tpc         ← 从 QQ 复制
└─ src/                     ← 本仓库源码
```

`.rdb` 和 `.tpc` 必须放在 `BinRelease-x64` 的**上一层**，程序会去那里加载界面资源。

以上目录结构以 QQ NT 9.9.30 为例。QQ 更新后，导出函数或内部结构可能会变，届时需要重新检查是否还兼容。

## 构建

需要：

- **Visual Studio**，并装好“使用 C++ 的桌面开发”工作负载，构建时会用到 MSVC 的 `cl`。
- **Python 3.13** 和 `pefile` 库：
  ```
  py -3.13 -m pip install pefile
  ```

然后运行：

```
src\build.bat
```

成功的话会输出 `BUILD OK`，并在 `BinRelease-x64\` 里生成 `OpenCa.dll` 和 `OpenQQScreenshot.exe`。

> `build.bat` 里写死了 VS 的 `vcvars64.bat` 路径（`C:\Program Files\Microsoft Visual Studio\18\Community\...`）。如果你装的版本或安装位置不同，先改这一行。

## 使用

双击 `BinRelease-x64\OpenQQScreenshot.exe`，会立即进入截图界面，用法和在 QQ 里截图一样：框选区域，然后用工具栏标注。

| 快捷键 | 作用 |
|---|---|
| `Enter` | 完成截图，图片复制到剪贴板，然后退出 |
| `Esc` | 取消截图并退出 |
| `Ctrl+S` | 另存为图片文件 |
| `Ctrl+Z` | 撤销上一步标注 |

### 设置全局快捷键

程序本身不常驻后台，每运行一次就截一次图。想用快捷键一键截图，可以这样设置：

1. 右键 `OpenQQScreenshot.exe` →“发送到”→“桌面快捷方式”（也可以把快捷方式放进开始菜单）。
2. 右键快捷方式 →“属性”，在“快捷键”一栏按下想用的组合键，比如 `Ctrl+Alt+A`。
3. 确定后就能用这个组合键直接截图。

### 日志

每次运行都会在 `BinRelease-x64\OpenQQScreenshot.log` 追加日志，记录启动、开始截图，以及截图界面发出的事件（如 `onScreenShotComplete`），出问题时可以先看这里。

## 免责声明

本项目与腾讯无关。QQ 及 QQ 截图相关的程序和资源版权归腾讯所有，本仓库不分发这些文件，仅供学习和个人使用。
