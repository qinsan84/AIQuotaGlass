# AIQuotaGlass

一款轻量、原生的 Windows 11 桌面毛玻璃悬浮窗小工具，用于实时查看 **Antigravity**（Gemini / Claude & GPT 共享额度）与 **ChatGPT (Codex)** 的 5 小时窗口及每周剩余额度。

> **致谢 / Co-authored by AI**  
> 本项目由 **Antigravity（Google DeepMind）** 与 **ChatGPT（OpenAI / Codex）** 协同设计与开发完成，人类作者（[@qinsan84](https://github.com/qinsan84)）负责需求定义、体验验收与实际环境测试。

---

## 核心特性

- **极低资源占用**：纯 Win32 + C++17 + DWM 原生实现，无 Electron / .NET 运行时依赖，单文件约 290 KB，常驻内存约 13 MB。
- **只读额度，不消耗配额**：
  - **Antigravity**：每 60 秒调用 `agy usage --json` 读取官方额度，支持一键切换查看 `Gemini` 或 `Claude / GPT` 共享额度。
  - **ChatGPT (Codex)**：双路实时刷新——每 5 秒增量扫描 `~/.codex/sessions/*.jsonl` 本地会话日志，同时每 60 秒通过本机 `codex.exe app-server` 的 `account/rateLimits/read` 接口直查官方最新额度（不发起对话、不耗额度），两者按时间戳取最新，解决提前重置或跨设备使用导致的旧值滞留。
- **两种界面形态**：
  - **双子胶囊（Capsule）**：支持收起（双环形进度条）与展开（完整 5 小时/每周进度条、重置倒计时、数据来源与更新时间）。
  - **任务栏细条（Strip）**：紧凑贴边，支持边缘吸附，不遮挡工作区。
- **Windows 11 毛玻璃质感**：支持浅色 / 深色烟熏玻璃切换、窗口置顶、拖拽锁定、多显示器与 Per-Monitor V2 DPI 自适应。
- **双应用联动**：支持配合 Antigravity 或 ChatGPT 桌面端一起启动，并在两个应用都关闭后自动退出。
- **旧数据提醒**：当某端数据超过 30 分钟未更新时，状态点自动变橙并显示 `旧数据 MM-DD HH:MM`，避免误判。

---

## 目录结构

```text
AIQuotaGlass/
├── README.md                 # 项目说明
├── CHANGELOG.md              # 更新日志
├── LICENSE                   # MIT 开源协议
└── native/                   # Win32 C++17 原生源码
    ├── main.cpp              # 窗口消息循环、定时器、托盘与交互
    ├── quota.h               # 零 DOM 流式 JSON 解析、日志增量扫描与官方查询
    ├── paint.h               # GDI/DIB 自绘抗锯齿界面与布局命中测试
    ├── config.h              # settings.json 配置读写
    ├── dual.h                # Antigravity / ChatGPT 桌面端启动与存活检测
    ├── app.rc                # 图标与版本资源
    ├── app.manifest          # Windows 11 兼容性与 DPI 清单
    ├── glass.ico             # 应用图标
    ├── build.ps1             # MinGW-w64 一键编译脚本
    └── tests/
        ├── check.h           # 界面渲染与基础自检 (--check)
        └── quota_regression.cpp  # 日志解析与实时查询回归测试
```

---

## 环境要求

- **运行环境**：Windows 11（64 位）
  - 如需显示 ChatGPT (Codex) 额度：已安装并登录 Microsoft Store 版 Codex / ChatGPT 桌面应用（包族 `OpenAI.Codex_2p2nqsd0c76g0`）。
  - 如需显示 Antigravity 额度：已安装并登录 `agy` CLI。
- **编译环境**：MinGW-w64 (`g++` 支持 C++17、`windres`) + PowerShell。

---

## 编译方法

1. 克隆仓库到本地（建议使用**纯英文路径**，避免部分 MinGW 工具链因中文临时目录报错）：
   ```powershell
   git clone https://github.com/qinsan84/AIQuotaGlass.git
   cd AIQuotaGlass\native
   ```
2. 如你的 `agy.exe` 路径与默认值不同，请先修改 `native/quota.h` 中的 `cli` 路径常量（默认 `E:\Gemini\CodexBridge\bin\agy.exe`）。
3. 确保 MinGW-w64 的 `bin` 目录已加入 `PATH`（脚本也会自动探测 `E:\mingw64\bin`），然后运行编译脚本：
   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
   ```
4. 编译产物位于 `native\build\AIQuotaGlass.exe`，可直接复制到任意目录独立运行。

### 运行测试

```powershell
# 1. 编译并运行解析与实时查询回归测试
g++ -DTEST_GLASS -I. -std=c++17 -O2 -municode -finput-charset=UTF-8 tests\quota_regression.cpp -o build\quota_regression.exe
.\build\quota_regression.exe

# 2. 编译带自检功能的测试版并运行界面/数据源检查
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test
.\build\CheckGlass.exe --check
```

---

## 使用方式

### 直接运行
双击 `AIQuotaGlass.exe` 即可独立运行。配置文件 `settings.json` 会自动保存在可执行文件同级目录。

- **左键拖动**：移动悬浮窗位置（可右键菜单开启"锁定位置"）。
- **右键菜单 / 托盘图标**：切换双子胶囊 / 任务栏细条、深色烟熏玻璃、窗口置顶、Antigravity 额度分组（Gemini / Claude & GPT）、立即刷新、隐藏或退出。

### 命令行参数（应用联动）

可以创建桌面快捷方式并附加以下参数，实现与桌面客户端联动：

| 参数 | 说明 |
| --- | --- |
| 无参数 | 独立常驻运行 |
| `--follow-apps` / `--follow-agy` | 跟随模式：检测到 Antigravity 或 ChatGPT 桌面窗口运行期间保持显示，全部关闭后自动退出 |
| `--launch-chatgpt --follow-apps` | 启动 ChatGPT (Codex) 桌面应用并开启跟随模式 |
| `--launch-agy "<Antigravity.exe路径>" --follow-agy` | 启动 Antigravity 并开启跟随模式 |

---

## 隐私与安全说明

- 本工具仅读取本机额度统计信息，**不缓存、不上传任何对话正文、账号凭据或 Token**。
- 所有本地会话日志文件均以流式只读方式扫描，内存中仅保留最新额度百分比、重置时间戳与文件读取偏移量。

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源。
