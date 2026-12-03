# Open-QQScreenshot

QQ截图独立版：不用启动 QQ，直接运行 QQ NT 自带的截图工具。

QQ 的截图程序 `QQScreenshot.exe` 启动后会先通过 IPC 连接 QQ 主进程，等 QQ 发出截图命令才开始截图，所以平时没法单独使用。本项目用一个代理 DLL 替掉这层 IPC，让它一启动就直接进入截图。

## 快速开始

1. 下载本仓库：`git clone`，或者在 GitHub 页面点 Code → Download ZIP 后解压。
2. 双击运行 `BinRelease-x64\OpenQQScreenshot.exe`。

仓库里已经带了构建好的程序和需要的 QQ 截图文件，不用安装 QQ，也不用自己构建。只有改了源码，或者要换成新版 QQ 的文件时，才需要看后面的“构建”和“更换 QQ 版本”两节。

运行环境：64 位 Windows 10/11。

## 原理

`QQScreenshot.exe` 从 `Camera.dll` 导入 4 个函数，本项目做了两件事：

1. **`OpenCa.dll`**（[src/opencam.c](src/opencam.c)）：代理 `Camera.dll`。
   - 其中 3 个导出通过 [src/opencam.def](src/opencam.def) 原样转发给 `Camera.dll`。
   - `IPCService::Init` 被替换：在 `IPCService` 里放一个假的 IPC 对象，再用定时器调用 `IPCService::DoCapture()`，相当于模拟 QQ 发来的截图命令。
   - 截图完成（`onScreenShotComplete`）或取消（`onScreenShotCancel`）后，程序自动退出。
2. **`OpenQQScreenshot.exe`**（由 [src/patch_exe.py](src/patch_exe.py) 生成）：复制一份 `QQScreenshot.exe`，只把导入表里的 `Camera.dll` 改成 `OpenCa.dll`。两个名字长度相同，所以只改这几个字节。改完后原有的数字签名会失效，脚本会把签名一并去掉。

原版的 `QQScreenshot.exe` 和 `Camera.dll` 都不会被修改。

## 文件结构

```
Open-QQScreenshot/
├─ BinRelease-x64/          ← 程序目录：QQ 原版截图程序和依赖 DLL，加上本项目生成的 2 个文件
├─ Config.rdb               ← QQ 原版界面资源
├─ Default.rdb              ← QQ 原版界面资源
├─ QQScreenShot.rdb         ← QQ 原版界面资源
├─ QQScreenShot.tpc         ← QQ 原版资源配置
└─ src/                     ← 本项目源码
```

`.rdb` 和 `.tpc` 必须放在 `BinRelease-x64` 的**上一层**，程序会去那里加载界面资源。如果你要把程序挪到别处，请连同这 4 个文件一起搬，并保持这个相对位置。

### 更换 QQ 版本

想换成你自己 QQ 里的版本时，先在 QQ NT 的安装目录里找到 `QQScreenShot` 文件夹，例如：

```
C:\Program Files\Tencent\QQNT\versions\<版本号>\resources\app\QQScreenShot\
```

把里面的 `BinRelease-x64\` 和 4 个资源文件覆盖到本仓库根目录，再运行一次 `src\build.bat`，重新生成 `OpenCa.dll` 和 `OpenQQScreenshot.exe`。QQ 更新后导出函数或内部结构可能会变，如果新版本跑不起来，先看日志。

### `BinRelease-x64` 文件清单

`BinRelease-x64` 里一共 68 个文件（不算运行时产生的日志）：66 个是 QQ 原版文件，2 个由本项目生成。

下面的“运行时加载”一栏，是截图界面打开后用进程模块列表实测出来的（Windows 10，用的是本仓库附带的这套文件）。各文件的用途是根据文件名和导入关系推测的，仅供参考。

**本项目生成（2 个，QQ 里没有，由 `src\build.bat` 生成）**

| 文件 | 说明 |
|---|---|
| `OpenQQScreenshot.exe` | 改过导入表的 `QQScreenshot.exe`，这是你要运行的程序 |
| `OpenCa.dll` | 代理 DLL，替代 `Camera.dll` 中的 `IPCService::Init` |

**截图主体（2 个）**

| 文件 | 运行时加载 | 说明 |
|---|---|---|
| `QQScreenshot.exe` | 否 | 原版截图程序，只在构建时作为 `patch_exe.py` 的输入 |
| `Camera.dll` | 是 | 截图功能本体（截图界面、标注工具、保存等），`OpenCa.dll` 会把 3 个函数转发给它 |

**QQ 框架和第三方库（22 个，运行时都会加载）**

| 文件 | 说明 |
|---|---|
| `GF.dll`、`Common.dll`、`AsyncTask.dll` | QQ 的界面框架、通用库和异步任务库，`QQScreenshot.exe` 直接依赖 |
| `xImage.dll`、`xGraphic32.dll`、`trpc_client.dll` | `Camera.dll` 直接依赖的图像、绘图和 RPC 库 |
| `arkFS.dll`、`arkGraphic.dll`、`arkImage.dll`、`arkIOStub.dll` | QQ 的 ark 系列库（文件系统、图形、图像、IO） |
| `jpeg8.dll`、`libpng.dll`、`libimagequant.dll`、`zlib.dll` | 图片编码和压缩 |
| `libexpat.dll`、`tinyxml.dll` | XML 解析，用于界面布局和配置 |
| `sqlite.dll`、`libcrypto-1_1-x64.dll` | SQLite 和 OpenSSL |
| `msvcp140.dll`、`vcruntime140.dll`、`vcruntime140_1.dll`、`vcomp140.dll` | VC++ 2015-2022 运行库（含 OpenMP） |

**运行时没有加载的（42 个）**

| 文件 | 说明 |
|---|---|
| `child-ipc-core-x64.dll` | QQ 的 IPC 库。`IPCService::Init` 已被替换，不会再连接 QQ，所以不会加载 |
| `ucrtbase.dll` | 通用 C 运行库 |
| `api-ms-win-core-*.dll`（25 个）、`api-ms-win-crt-*.dll`（15 个） | Windows API Set 转发 DLL |

`ucrtbase.dll` 和 `api-ms-win-*.dll` 在 Windows 10/11 上会直接使用系统自带的版本，所以本地这份没有被加载。但在老系统（Windows 7/8.1 没装 UCRT 更新）上可能需要它们，**建议整个文件夹照搬，不要精简**。

QQ 更新后文件名单可能会变。如果换版本后提示缺少某个 DLL，去 QQ 新版的 `QQScreenShot\BinRelease-x64` 里找同名文件补上即可。

## 构建

仓库里已经附带构建好的 `OpenCa.dll` 和 `OpenQQScreenshot.exe`。只有改了 `src/` 里的源码，或者换了 QQ 版本，才需要重新构建。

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

本项目与腾讯无关，未经腾讯授权或认可。本仓库附带的 QQ 截图程序、DLL 和界面资源（`BinRelease-x64/` 中除 `OpenCa.dll`、`OpenQQScreenshot.exe` 以外的文件，以及 `*.rdb`、`*.tpc`）版权归腾讯所有，仅供学习和个人使用，请勿用于商业用途。如果权利人认为不妥，请提 Issue 联系，我们会删除。
