**[English](README.md) | 简体中文**

# KBQuick Demo V0.15.0

简约快捷的本地文本编辑器，支持 Markdown。使用 QScintilla 纯文本编辑 + cmark-gfm 内嵌解析浏览器实时预览，较低的内存占用，后台常驻，全局快捷键一键呼出。

---

## 项目概述

KBQuick 是一款面向 Windows 平台的本地原生 Markdown 编辑器，核心理念是 **快速启动、流畅编辑、常驻后台**。采用 "Source Editor + cmark-gfm C API + External Browser Live Preview" 架构，编辑器专注纯文本输入，cmark-gfm 负责高性能 Markdown→HTML fragment 转换，系统浏览器负责渲染，避免嵌入 Chromium/WebView 等重量级运行时。

> 当前为测试版，数据保存可能不稳定，仅供日常不重要的情景使用！
> It is currently in the beta version. The data storage may be unstable. It is only suitable for daily, non-essential scenarios!

![Overview](README/i01.jpg)

### 核心特性

- **QScintilla 文本引擎**：基于 QScintilla 2.14.1 的工业级文本编辑器，原生支持 IME、Undo/Redo、大文件编辑、语法高亮
- **cmark-gfm 内嵌解析**：Ctrl+B 一键启动浏览器预览，cmark-gfm 0.29.0.gfm.13 C API 直接将 Markdown 转为 HTML fragment（无需外部进程），支持 GFM 扩展语法（表格、删除线、任务列表、自动链接等）
- **GitHub 风格渲染**：内置 github-markdown-css + Prism.js 代码高亮 + KaTeX 数学公式渲染 + 代码块自动换行，预览效果与 GitHub 一致
- **Runtime 渲染运行时**：完整的前端资源目录（CSS/JS/KaTeX/Mermaid/Prism），浏览器通过绝对 `file://` URL 引用（不受 `<base>` 标签干扰），利用浏览器缓存，HTML 文件极小
- **Template Injection**：cmark-gfm 输出 HTML 片段 → `preview_template.html` 模板 `{{CONTENT}}`/`{{CSS_DIR}}`/`{{JS_DIR}}` 替换 → 完整页面
- **Live Reload**：`version.js` + `<script>` 标签注入机制（`file://` 协议下唯一可靠方式），C++ 更新版本号 → 浏览器轮询检测 → 自动 `location.reload()`
- **工作目录机制**：以单一文件夹作为工作目录（通过设置工作文档隐式确定），所有新建文档均在此目录下创建
- **一文件夹即一文档**：每个文档是一个 `.kbqnote` 文件夹（兼容旧版 `.note`），Markdown 文本和图片资源存放在一起，便于打包、传输和备份
- **后台常驻**：启动后最小化到系统托盘，不占用任务栏空间
- **全局快捷键**：按下 `Alt + Z` 一键呼出/隐藏窗口
- **自动保存**：停止输入 500ms 后自动防抖保存（含 dirty 标记检查）；切换文档时先保存再切换
- **行号悬浮显示**：双击底栏右侧行列号区域切换行号叠加层显示/隐藏，滚动时自动隐藏（性能优化），点击叠加层也可关闭
- **搜索功能**：Ctrl+Alt+/ 打开搜索栏，支持文本查找、大小写敏感、全字匹配、正则表达式，匹配项高亮显示，F3/Shift+F3 导航，纯文本搜索使用 Scintilla 原生 API（零拷贝）
- **编辑器增强**：括号匹配高亮、换行视觉标记、空白字符可视化（缩进后空白显示为小点）、当前行高亮、多选/矩形选区（Ctrl+点击多选，Alt+拖动矩形选区）、缩放功能（Ctrl+滚轮/Ctrl+=/Ctrl+-/Ctrl+0）、选中文字深灰色背景
- **文件管理**：双击底栏文件名进入文件管理视图，左栏显示工作目录文件，右栏显示最近打开文件，双击即可打开，Esc 退出
- **文件重命名**：编辑器右键菜单重命名当前文件；文件管理状态下 Ctrl+双击列表项或 Ctrl+双击底栏文件名进入重命名模式，Enter 确认，Esc 取消，重名检测
- **状态指示器**：底栏最左侧的状态色块实时反映文档保存状态（绿色=已保存，红色=未保存），双击色块进入待处理项视图查看文档状态详情
- **最近文件列表**：自动记录最近打开的 20 个文档，持久化到配置文件
- **开机自启**：支持注册 Windows 开机启动项，开机后静默驻留后台
- **历史剪贴板**：后台常驻监控系统剪贴板，自动记录文本、图片、文件/目录列表历史；单击托盘图标或菜单"剪贴板历史"弹出悬浮面板，单击条目即复制回剪贴板，支持暂停监控、清空历史
- **窗口置顶**：主编辑器窗口默认始终位于所有其他窗口最前，Alt+Z 呼出时所见即所得；托盘菜单"窗口置顶"开关可随时切换，状态持久化
- **性能优化**：消除按键时全文深拷贝，cmark-gfm 扩展缓存，HTML 模板缓存，按需获取文本，QLockFile 单实例检测，预览文件去除 fsync，资源路径缓存，行号字体缓存，HtmlTemplate URL 缓存，MetaJson 改用 QJsonDocument，ConfigManager 延迟保存，新建文档文件名检查优化，cmark-gfm 编码转换优化，预览 UTF-8 全程零拷贝，Document 文本双重存储消除，保存直接 UTF-8 写入，搜索容器内存优化

### 配置存储

所有设置保存在程序同目录下的 `setting/config.json`（JSON 格式），当前存储：
- 窗口位置和大小
- 工作文档路径（由此隐式确定工作目录 = 文档父目录）
- 最近打开文件列表（最多 20 条）
- 窗口置顶开关（`always_on_top`，默认开启）
- 剪贴板历史条数上限（默认 2000 条）
- 剪贴板监控开关（默认开启）
- 剪贴板历史显示边界（默认 180 天，磁盘数据仍保留）
- 剪贴板历史分片最大行数（默认 10000 行）

```json
{
    "window_x": 100,
    "window_y": 100,
    "window_w": 800,
    "window_h": 600,
    "work_document": "D:/Notes/快速笔记.kbqnote",
    "recent_files": [
        "D:/Notes/快速笔记.kbqnote",
        "D:/Notes/会议记录.kbqnote"
    ],
    "always_on_top": true,
    "clipboard_max_entries": 2000,
    "clipboard_monitor_enabled": true,
    "clipboard_history_days": 180,
    "clipboard_file_max_lines": 10000
}
```

### 文档格式

```
MyDoc.kbqnote/
├── content.md      # Markdown 内容
├── meta.json       # 文档元数据（标题、创建时间等）
└── assets/         # 图片等资源文件
```

---

## 运转流程

### 1. 启动与欢迎界面

- 打开程序，首先显示**欢迎界面**。欢迎界面上展示提示信息、快捷键一览和版本号。
- **点击欢迎界面任意位置** 或 **按 Esc**，进入下一步。

### 2. 工作目录初始化

- 程序判断是否已设置工作文档：
  - **首次使用（未设置）**：弹出"选择工作目录"窗口 → 用户选择一个文件夹 → 程序自动在该工作目录下新建一个 `.kbqnote` 文档 → 进入编辑器并打开该文档
  - **已设置工作文档**：直接进入编辑器并加载该文档

### 3. 编辑器与欢迎界面切换

- **进入欢迎界面**：在编辑器中按 Esc，跳转到欢迎界面
- **返回编辑器**：在欢迎界面上点击任意位置或按 Esc，返回到编辑器

### 4. 核心操作

| 快捷键 | 功能 | 切换前自动保存 |
|--------|------|:---:|
| `Ctrl+S` | 手动保存当前文档 | — |
| `Ctrl+N` | 在当前工作目录内新建 `.kbqnote` 文档并切换 | ✓ |
| `Ctrl+O` | 选择一个已有文档，将其父目录设为新工作目录并打开 | ✓ |
| `Ctrl+Shift+S` | 设置新的工作目录，在该目录下新建 `.kbqnote` 文档并切换 | ✓ |
| `Ctrl+B` | 启动/停止浏览器预览 | — |
| `Ctrl+Alt+/` | 打开/关闭搜索栏 | — |
| `Ctrl+=` | 放大 | — |
| `Ctrl+-` | 缩小 | — |
| `Ctrl+0` | 重置缩放 | — |
| `F3` / `Shift+F3` | 搜索：下一个/上一个匹配 | — |

### 5. 搜索功能

- **激活**：在正常编辑状态下按 `Ctrl+Alt+/`，底栏切换为搜索栏
- **搜索栏**：输入框（即时匹配）+ ↑↓导航 + Aa（大小写）/ ab（全字）/ .*（正则）切换按钮 + ✕ 关闭
- **匹配高亮**：所有匹配项浅黄色背景，当前匹配项橙色边框
- **导航**：F3 / Shift+F3 / Enter / Shift+Enter 在匹配项间跳转
- **退出**：✕ 按钮 / Ctrl+Alt+/（开关式）/ Esc

### 6. 文件管理

- **进入**：双击底栏左侧文件名，编辑区替换为双栏文件列表
  - 左栏：工作目录下的所有 `.kbqnote` 文档
  - 右栏：最近打开的文档（按时间倒序，最多 20 条）
- **打开文件**：双击列表项直接打开并退出文件管理
- **选择文件**：单击列表项，底栏显示选中文件名
- **重命名**：Ctrl+双击列表项或 Ctrl+双击底栏文件名 → 输入框编辑 → Enter 确认 / Esc 取消（重名弹窗提示）
- **退出**：关闭按钮 / Esc

### 7. 状态指示器与待处理项

底栏最左侧有一个状态色块，实时反映当前文档的保存状态：

- **绿色**：文档已保存，无未保存修改
- **红色**：文档有未保存修改（编辑内容后自动变红，保存后恢复绿色）

**色块颜色变化时机**：
- 打开文档时 → 绿色
- 编辑内容后（触发自动保存定时器）→ 红色
- 保存完成（手动 Ctrl+S 或自动保存）→ 绿色

**待处理项视图**：双击状态色块，编辑区替换为待处理项面板，显示：
- 文档保存状态（已保存/未保存）
- 最后保存时间（从 meta.json 读取）
- 文档保存路径

当前待处理项仅包含文档保存状态这一项通知性内容，不影响色块颜色（色块始终为绿色）。未来可扩展更多待处理项类型。

**退出**：关闭按钮 / Esc

### 8. 切换文档的统一规则

通过 Ctrl+N、Ctrl+O、Ctrl+Shift+S 等操作导致当前文档发生切换时，**都会先将当前文档保存**，再执行后续切换流程。

### 9. 剪贴板历史面板

- **弹出**：单击托盘图标或托盘右键菜单"剪贴板历史"
- **面板**：托盘上方无边框悬浮面板（宽度约为屏宽 1/4），条目旧→新排列，弹出时自动选中最新一条
- **复制**：单击条目复制到剪贴板并关闭面板；Ctrl+单击仅复制不关闭；Enter 复制选中并关闭，Ctrl+C 仅复制
- **导航**：↑/↓ 选择条目，Esc 关闭面板；面板失焦自动关闭，并还原焦点到之前的前台窗口
- **管理**：托盘菜单"暂停监控"暂停记录（恢复后不补录）、"清空历史"清空历史记录
- **数据存储**：`clipboard_data/history/` JSONL 分片保存文本/文件列表，`clipboard_data/images/` 按日期保存图片原图与缩略图

### 10. 窗口置顶

- 主编辑器窗口默认**置顶**，始终位于其他所有窗口最前；Alt+Z 呼出/隐藏后仍保持置顶，按下快捷键即可见
- 托盘菜单"窗口置顶"开关可随时开启/关闭，状态保存到 `setting/config.json` 的 `always_on_top`（默认开启）
- 仅主编辑器窗口置顶；剪贴板面板、浏览器预览等其他窗口不置顶

---

## 构建指南

### 前置条件

1. Visual Studio 2022 Community（含"使用 C++ 的桌面开发"工作负载）
2. Qt 6.8.3 for MSVC 2022 64-bit
3. CMake ≥ 3.16

### 构建步骤

```powershell
# 配置（默认启用 spdlog 日志，链接 spdlog + fmt）
cmake -B build -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"

# 配置（禁用日志，零开销发布模式，不链接 spdlog + fmt）
# cmake -B build -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" "-DCMAKE_POLICY_VERSION_MINIMUM=3.5" -DKBQUICK_ENABLE_LOGGING=OFF

cmake --build build --config Release
# Qt 运行时 + runtime/ 自动部署
```

> **日志编译开关**：`KBQUICK_ENABLE_LOGGING` 选项控制是否启用 spdlog 日志（默认 `ON`）。切换后需重新执行 `cmake -B build`，不能只 `cmake --build`。

或使用构建脚本（已作为模板入库，环境路径留空；运行前请先在脚本顶部填入本机环境路径：`$vcvars`、`$cmake`、`$windeployqt`、`$qtPrefix`）：

```powershell
.\build-release.ps1   # Release 构建
.\build-debug.ps1     # Debug 构建
```

两个脚本与上面的手动命令等价，都会自动完成「清理 → 配置 → 编译 → windeployqt 部署 Qt 运行时」，区别如下：

| 脚本 | CMake 配置 | windeployqt | 输出目录 | 适用场景 |
| --- | --- | --- | --- | --- |
| `build-release.ps1` | `--config Release` | `--release` | `build-release\Release\KBQuick.exe` | 发布 / 分发正式版本 |
| `build-debug.ps1` | `--config Debug` | `--debug` | `build-debug\Debug\KBQuick.exe` | 开发 / 调试（含调试符号） |

### 部署产物

构建产物所在目录取决于构建方式：

- 手动构建：`build/Release/`
- `build-release.ps1`：`build-release/Release/`
- `build-debug.ps1`：`build-debug/Debug/`

目录结构一致（以 Release 产物为例）：

```
build-release/Release/
├── KBQuick.exe
├── runtime/
│   ├── css/
│   ├── js/
│   ├── templates/
│   └── preview/
├── Qt6Core.dll / Qt6Gui.dll / Qt6Widgets.dll / ...
└── platforms/ iconengines/ ...
```

---

## 快捷键

| 快捷键 | 功能 | 切换前保存 |
|--------|------|:---:|
| `点击 / Esc` | 从欢迎界面进入编辑器 | — |
| `Esc` | 从编辑器返回欢迎界面 / 退出搜索 / 退出文件管理 | — |
| `Ctrl+S` | 保存当前文档 | — |
| `Ctrl+N` | 在工作目录新建文档 | ✓ |
| `Ctrl+O` | 打开文档（设父目录为工作目录） | ✓ |
| `Ctrl+Shift+S` | 设置新工作目录 | ✓ |
| `Ctrl+B` | 启动/停止浏览器预览 | — |
| `Ctrl+Alt+/` | 打开/关闭搜索栏 | — |
| `F3` / `Shift+F3` | 搜索：下一个/上一个匹配 | — |
| `Ctrl+Z` / `Ctrl+Y` | 撤销/重做 | — |
| `Alt+Z` | 全局呼出/隐藏窗口 | — |

### 底栏交互

| 操作 | 功能 | 适用状态 |
|------|------|---------|
| 双击底栏状态色块 | 进入待处理项视图 | 正常编辑 |
| 双击底栏文件名 | 进入文件管理 | 正常编辑 |
| 双击底栏行列号 | 切换行号叠加层显示/隐藏 | 正常编辑 |
| 拖动底栏 | 移动窗口 | 任意 |
| Ctrl+双击底栏文件名 | 进入重命名模式 | 文件管理 |
| Ctrl+双击列表项 | 进入重命名模式 | 文件管理 |
| Esc | 关闭搜索/退出文件管理/退出待处理项/取消重命名 | 搜索/文件管理/待处理项 |

### 编辑器交互

| 操作 | 功能 |
|------|------|
| 双击底栏行列号区域 | 切换行号叠加层显示/隐藏 |
| 滚动页面 | 自动隐藏行号叠加层（性能优化） |
| 点击行号叠加层 | 关闭行号叠加层 |
| Ctrl+滚轮 | 缩放编辑器字体 |
| Ctrl+点击 | 多选光标 |
| Alt+拖动 | 矩形选区 |
| 右键菜单 | 重命名当前文件 |
| 鼠标悬停右侧区域 | 显示滚动条 |
| 鼠标移开右侧区域 | 800ms 后隐藏滚动条 |

### 剪贴板面板交互

| 操作 | 功能 |
|------|------|
| 单击托盘图标 | 弹出剪贴板面板 |
| 单击条目 | 复制到剪贴板并关闭面板 |
| Ctrl+单击条目 | 仅复制，不关闭面板 |
| ↑ / ↓ | 选择上一条 / 下一条 |
| Enter | 复制选中条目并关闭面板 |
| Ctrl+C | 复制选中条目 |
| Esc | 关闭面板 |

---

## 命令行参数

| 参数 | 说明 |
|------|------|
| `--autostart` | 开机自启模式：程序静默启动并最小化到系统托盘，不显示主窗口。由 Windows 注册表开机启动项自动传入，普通启动无需指定 |

使用示例：
```powershell
KBQuick.exe              # 正常启动，显示主窗口
KBQuick.exe --autostart  # 静默启动，最小化到托盘
```

---

## 常见问题

### 首次启动弹窗选目录后程序退出

"选择工作目录"对话框取消时，程序会退出。正常使用时请选择一个文件夹作为工作目录。

### cmark-gfm 转换失败

cmark-gfm 作为静态库内嵌到 KBQuick.exe 中，无需外部文件。如果预览返回空结果，检查日志中是否有 "cmark-gfm extension not found" 警告。

### 预览页面样式丢失

确保 `runtime/` 目录位于 KBQuick.exe 同目录下。CMake 构建时会自动复制。预览 HTML 通过绝对 `file://` URL 引用 CSS/JS/KaTeX 等资源，不受 `<base>` 标签干扰。

### 数学公式（KaTeX）不渲染

cmark-gfm 不处理数学公式，`$...$` 和 `$$...$$` 作为纯文本保留。KaTeX 的 `auto-render.min.js` 负责扫描文本节点并渲染数学公式。如果公式仍不渲染，检查浏览器控制台是否报字体加载错误。

### Mermaid 图表渲染

Mermaid 已启用。在 Markdown 中用围栏代码块（标注语言为 `mermaid`）书写图表，即可在浏览器预览中渲染。运行时产物 `runtime/mermaid/mermaid.min.js` 随应用一同分发，无需额外构建。

### 全局热键不生效

以管理员权限运行程序。部分安全软件可能拦截全局热键注册。

### 程序安装在 Program Files 后预览/日志不工作

KBQuick 需要在应用目录下写入日志（`log/`）和预览临时文件（`runtime/preview/`）。如果安装在 `Program Files` 等受保护目录，非管理员用户没有写入权限。启动时程序会自动检测并弹窗提示，选择"以管理员身份重新运行"即可。或将程序安装到非受保护目录（如 `D:\KBQuick`）。

### 中文路径/中文文档名崩溃

KBQuick 全程使用 `std::wstring`（UTF-16）构造 `std::filesystem::path`，确保中文路径和文档名（如"未命名文档.kbqnote"）在 Windows MSVC 上正常工作。`meta.title` 使用 UTF-8 编码存储，读写时通过 `QString::toUtf8()` / `QString::fromUtf8()` 转换。

### 剪贴板历史数据存储在哪里

KBQuick 在程序同目录下创建 `clipboard_data/` 保存剪贴板历史：`history/` 为 JSONL 分片（每条记录一行，文本/文件列表），`images/` 按日期目录保存图片原图与缩略图；显示边界（默认 180 天）、条数上限（默认 2000）、分片行数（默认 10000）等可通过 `setting/config.json` 调整。删除 `clipboard_data/` 目录即可清空全部历史。

---

# 更新日志

## v0.15.0

* **图片/视频拖拽与粘贴插入**：把图片或视频文件拖入编辑器窗口松开、或复制文件后在光标处粘贴（Ctrl+V），都会自动在光标处插入 Markdown 引用，并把资源复制到当前文档 bundle 的 `assets/images/` 或 `assets/videos/` 下；重名文件自动生成唯一文件名，不覆盖已有文件。
* **媒体文件大小阈值**：超过可配置阈值（默认 10MB，对应 `setting/config.json` 中的 `media_size_limit_mb`）的文件会弹窗提示，可选择「复制到文档」或「引用绝对地址」，并明确告知绝对地址在源文件被移动、重命名或删除后将无法再链接到。
* **视频预览**：视频引用与图片共用同一套标准 Markdown 语法——`![标题](assets/videos/x.mp4)`，预览时按文件扩展名推断并渲染为可播放的 `<video>` 播放器，不引入任何私有标记。
* **Mermaid 图表渲染**：` ```mermaid ` 围栏代码块在浏览器预览中渲染为图表，运行时采用本地 UMD 版 Mermaid（`runtime/mermaid/mermaid.min.js`），断网亦可使用；渲染失败时保留原始代码块，便于查看源码排错。


## v0.14.1

- 优化了Markdown的网页渲染

## v0.14.0
* **历史剪贴板**：新增剪贴板历史子系统（监控器/存储/面板），后台常驻记录复制内容，支持文本、图片、文件/目录列表三种类型。
* **剪贴板监控**：QClipboard dataChanged 主通道 + GetClipboardSequenceNumber 500ms 轮询兜底，200ms 防抖合并，序列号/内容指纹/自我回写三层过滤去重，避免重复记录。
* **剪贴板存储**：内存滑动窗口（默认最多 2000 条）+ JSONL 分片持久化到 `clipboard_data/history/`（每片最多 10000 行），图片原图与缩略图按日期目录保存；磁盘历史永久保留，显示边界默认 180 天。
* **剪贴板面板**：托盘上方弹出无边框悬浮面板（屏宽 1/4），条目旧→新排列，单击条目复制并关闭、Ctrl+单击仅复制；支持 ↑/↓/Enter/Ctrl+C/Esc 键盘导航，失焦自动关闭并还原焦点到之前的前台窗口；缩略图延迟加载 + 缓存。
* **托盘集成**：托盘菜单新增"剪贴板历史""暂停监控""清空历史"，单击托盘图标直接弹出剪贴板面板。
* **主窗口置顶**：主编辑器窗口默认始终位于所有其他窗口最前，按下 Alt+Z 快捷键呼出窗口时所见即所得，不会被其他窗口遮挡；托盘菜单新增"窗口置顶"开关，可随时开启/关闭。
* **置顶状态持久化**：置顶开关状态保存到 `setting/config.json` 的 `always_on_top` 字段，重启后自动恢复上次选择（默认开启）。


