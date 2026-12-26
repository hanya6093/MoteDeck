# 004 · 工程骨架实施方案

对应[需求](spec.md)，实际进度、审查结论和验收结果见[任务清单](tasks.md)。以下路径除根工程和第三方说明外均相对 `apps/windows/motedeck-cpp/`。使用 [002 构建边界](../002-client-architecture/spec.md)和 [001 通用方案](../001-client-conventions/plan.md)。本次仅更新状态说明，已审契约保持不变。

## 工程组织 · AC-01、AC-02、AC-06

1. 根 `CMakeLists.txt` 使用 `cmake_minimum_required(VERSION 3.24.2)`、`project(MoteDeck LANGUAGES CXX)`、`include(CTest)` 和 `add_subdirectory(apps/windows/motedeck-cpp)`。拒绝源内构建。验证命令显式选择 VS 2022、`-A x64 -T v143`。在查找 Qt 前要求 Windows、MSVC、8 字节指针和 x64 编译目标。VS 核对 `CMAKE_VS_PLATFORM_NAME`，明确拒绝 Win32、ARM64 等其他架构。禁止嵌入本机绝对路径。
2. 客户端 `CMakeLists.txt` 先按下节核对 Qt，再管理项目自有目标的 C++17、禁用扩展、MSVC `/utf-8`、`/W4` 及多配置输出属性。先加入 `src`，只在 `BUILD_TESTING` 为真时加入 `tests`。避免目录级链接、通配搜集源文件和把项目警告选项强加给第三方。
3. `src/CMakeLists.txt` 组织四入口和六个显式 `STATIC` 库。其中 `buttons/`、`ipc/`、`watchdog/` 分别有 `CMakeLists.txt`，最后一个定义 Watchdog 程序。每个库有可编译实现，头文件从 `src` 起引用。公开头依赖用 `PUBLIC` 传递，其余用 `PRIVATE`。所有可执行程序只私有链接。后续按职责增加源文件，不在本步添加空目录、空实现或备用业务接口。
4. 使用 CMake 的动态 MSVC 运行库选择 `MultiThreaded$<$<CONFIG:Debug>:Debug>DLL`，匹配 Qt 和测试库。四个程序使用 `add_executable(... WIN32 ...)`、标准 `int main(int argc, char** argv)` 及 Qt 5 的 WinMain 支持，普通权限启动。入口和自有静态库在 Release 同时启用编译调试信息 `/Zi` 与原优化，四个程序 Release 链接 `/DEBUG:FULL /OPT:REF /OPT:ICF /INCREMENTAL:NO`，不禁用优化来换取断点。
5. 以 `CMAKE_BINARY_DIR` 为根。程序、六个项目库、三个测试程序和四个链接符号分别使用 `bin/$<CONFIG>/`、`lib/$<CONFIG>/`、`tests/$<CONFIG>/`、`symbols/$<CONFIG>/`。用含生成器表达式的目标属性避免 VS 重复附加配置名。链接 PDB 用 `PDB_OUTPUT_DIRECTORY` 和程序同名，编译器中间 PDB 留在目标私有目录。后续按版本归档链接 PDB，不放入运行包。

### Qt 版本、来源与架构 · AC-01、AC-06

1. 用本机 `QT5_ROOT` 作为 `-DCMAKE_PREFIX_PATH` 的首个前缀，记其真实路径为 P。配置时先检查该前缀和 `P/lib/cmake/Qt5/Qt5Config.cmake`。错误或缺失立即失败，禁止跳到下一前缀。将 Qt5、Qt5Core、Qt5Gui、Qt5Widgets 的 `*_DIR` 限定在 P 下对应的 `lib/cmake/<包名>`。显式指定或缓存的其他目录与之冲突时报告冲突，要求用正确前缀和新构建目录重试。
2. 只在 `P/lib/cmake/Qt5` 用 `find_package(Qt5 5.13.2 EXACT CONFIG REQUIRED COMPONENTS Core Gui Widgets PATHS "${P}/lib/cmake/Qt5" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)` 查找。核对实际解析的四个包配置路径和版本均来自该前缀且恰为 5.13.2，包括组件的 `*_VERSION_STRING`。在 `Qt5::Core` 的包含目录核对 `mkspecs/win32-msvc`，核对 `Qt5::moc` 来自 `P/bin`。路径比较先解析真实路径并按目录边界比较。
3. 逐个检查 `Qt5::Core`、`Qt5::Gui`、`Qt5::Widgets` 两种配置的 `IMPORTED_IMPLIB_DEBUG/RELEASE` 和 `IMPORTED_LOCATION_DEBUG/RELEASE`。要求分别指向 `P/lib` 的 MSVC `.lib` 和 `P/bin` 的 `.dll`，Debug 用带 `d` 后缀的文件。核对 `Qt5::WinMain` 对应的 `qtmaind.lib`、`qtmain.lib` 同源。输出选定前缀、版本、平台和逐配置文件名供复核。
4. 配置阶段在构建树中用 CMake 3.24 的 `try_compile` 可执行文件模式验证实际导入库。分别设置局部 `CMAKE_TRY_COMPILE_CONFIGURATION` 为 Debug、Release，使用独立目录和结果变量，不沿用旧检查缓存。探针用 C++17，要求 `_M_X64`、8 字节指针及 `QT_VERSION == QT_VERSION_CHECK(5, 13, 2)`。以三个 Qt 导入目标链接，显式调用 `qVersion()`、构造 `QImage` 和 `QApplication`，使链接器必须从三个模块解析符号。只编译链接，不运行。任一失败时给出配置、MSVC x64 要求和原始编译或链接诊断并终止，不以目录名或文件扩展名判断架构。

上述检查先于测试依赖获取。错误前缀、错误版本、错误目标架构和恢复的可复核步骤见[清单 D](tasks.md)。

## 静态库与接口 · AC-02、AC-04

接口位于 `motedeck` 命名空间，表内的子命名空间相对该根。除注明的常量外，声明在所列头文件，实现放在同目录同名 `.cpp`。字符串视图指向静态常量。标识符只用于程序内部，禁止直接把枚举内存写入协议。

| 库与直接依赖 | 文件和对调用者的承诺 |
| --- | --- |
| `motedeck_core`，仅标准库 | `core/process_role.h` 声明 `enum class ProcessRole : std::uint8_t { Widget, Service, Receiver, Watchdog }` 和 `std::string_view processRoleName(ProcessRole) noexcept`。返回与枚举拼写一致的名称，非法值返回空视图。`core/remote_profile.h` 提供 `inline constexpr std::string_view kRemoteProfileId{"chromecast-remote"}`。 |
| `motedeck_ipc`，公开 core | `ipc/protocol/channel.h` 定义 `ipc::Channel` 作用域枚举及 `ipc::ChannelEndpoints { ProcessRole creator; ProcessRole connector; }`。`std::optional<ChannelEndpoints> channelEndpoints(Channel) noexcept` 在 `ipc` 下按下表查询，未知值返回 `std::nullopt`。T02b 再定编解码、角色校验与传输。 |
| `motedeck_buttons`，私有 core | `buttons/ordinary_buttons.h` 在 `buttons` 下声明 `using OrdinaryButtonIds = std::array<std::string_view, 14>` 和 `const OrdinaryButtonIds& ordinaryButtonIds() noexcept`。依[原版热点](../../apps/windows/motedeck/src/motedeck/remote_layout.py)顺序去掉 `mic`，返回 `up, left, ok, right, down, back, home, volume_mute, youtube, netflix, power, input_source, volume_up, volume_down`。不从键名推断报告格式或动作。 |
| `motedeck_services`，私有 core | `services/profile_support.h` 定义 `bool services::supportsProfile(std::string_view id) noexcept`，仅精确等于 `kRemoteProfileId` 时为真。拒绝空值、设备显示名和其他型号作为活动档案。此判断不用于过滤保存数据。 |
| `motedeck_windows`，私有 Windows Kernel32 | `platform/windows/process_identity.h` 声明 `std::uint32_t windows::currentProcessId() noexcept`，在实现内调用 `GetCurrentProcessId`。公共头不包含 Windows 头。进程号仅检查本进程环境，不作为鉴权依据。 |
| `motedeck_ui`，公开 `Qt5::Widgets` | `ui/main_window.h` 声明 `ui::MainWindow`，继承 `QMainWindow`，包含 `Q_OBJECT`，构造函数接收可空 `QWidget* parent`，默认 `nullptr`。在本目标列出头文件并启用 `AUTOMOC`。首次有 `.ui` 或 `.qrc` 时按目标启用相应工具。 |

| `ipc::Channel` | 创建者 | 连接者 |
| --- | --- | --- |
| Settings | Service | Widget |
| Management | Watchdog | Widget |
| ServiceHealth | Watchdog | Service |
| ReceiverHealth | Watchdog | Receiver |
| ReceiverControl | Service | Receiver |

## 四个入口 · AC-01 至 AC-04

每个程序由入口固定角色，直接链接 `motedeck_core`、`motedeck_windows`、`motedeck_ipc` 和 `Qt5::Core`，仅构造一个应用对象。核对角色名非空及本进程号非零，失败返回 `EXIT_FAILURE`。使用角色名设置应用名，按下表初始化，不作用于其他进程。由 `QTimer::singleShot` 在事件循环首次调度时调用具名的 `QCoreApplication::quit`，返回 `exec()` 结果，按栈生命周期先销毁窗口再销毁应用。不要对生产入口强制设置 `offscreen`，不要为骨架加入长期保留的测试开关。

| 可执行目标 | 源文件 | 额外链接与初始化 |
| --- | --- | --- |
| `MoteDeckWidget` | `src/app/widget_main.cpp` | 链接 `motedeck_ui`。创建 `QApplication` 和隐藏的 `ui::MainWindow`。按[原窗口](../../apps/windows/motedeck/src/motedeck/qml/main.qml)设 `Qt::Window` 与 `Qt::FramelessWindowHint`，固定 880 × 660，不写内嵌样式或占位文案。 |
| `MoteDeckService` | `src/app/service_main.cpp` | 链接 `motedeck_services`、`motedeck_buttons`。创建 `QCoreApplication`。本步只校验内置档案和键表可用，失败返回 `EXIT_FAILURE`。 |
| `MoteDeckReceiver` | `src/receiver/main.cpp` | `QCoreApplication`，不申请权限或打开设备。 |
| `MoteDeckWatchdog` | `src/watchdog/main.cpp` | `QCoreApplication`，不创建监控对象或启动其他程序。 |

入口使用英文源码和具名函数。T02c 接通日志与 IPC 后由对应的生命周期任务替换一次性退出，不将隐藏窗口作为最终交互。T04 首次引入文案和控件时按 001 T03–T05 接入翻译和 QSS。旧版 `--settings`、自动连接开关、关闭到托盘、草稿和退出确认留在 T04，不改写旧版入口。

## 依赖与失败处理 · AC-02、AC-05、AC-06

| 阶段与依赖 | 选择、替代与分发影响 |
| --- | --- |
| 构建用 CMake 3.24.2、VS 2022 v143、Windows SDK、Qt 工具 | 沿用既定工具链，优先多配置 VS 生成器。无需增加 Ninja、脚本解释器或另一套 UI 生成工具。构建工具不分发。记录实际 SDK、Qt 与编译器版本。 |
| 运行用 MSVC 动态运行库、Windows 系统库、Qt 5.13.2 MSVC x64 | Core 支持应用循环及后续翻译，Widget 经 Widgets 引入 Gui，使用 Windows 平台插件。沿用开源 Qt 5 动态库的 LGPLv3 选项，无 Qt Quick 或独立 UI 框架。Windows 系统库由系统提供。记录 Qt DLL、平台插件及 MSVC 运行库为首包候选，体积按 001 T08 实测，不虚报增量。 |
| 测试用 GoogleTest v1.14.0，BSD-3-Clause | 沿用 [003 探针](../003-native-input-validation/tasks.md)的版本，复用 CTest，无需另一套断言框架。禁用 GoogleMock 和安装。测试库、程序、Qt 离屏插件均不因测试进入发布包，预计运行包增量为零。 |

实现时在根 [THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md)追加独立的 C++ 开发说明，注明版本、用途、来源、许可及分发边界，保留原 Python 条目。T01 不分发 Qt 二进制。发布前按实际文件复核许可材料及对应源码。

- 仅 `tests/CMakeLists.txt` 包含 `FetchContent` 和 `GoogleTest`。默认取得 `https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz`，可用 `MOTEDECK_GTEST_ARCHIVE`（`CACHE FILEPATH`，默认空）选择本地同一归档。两种方式都交给 `FetchContent_Declare(googletest ...)`，使用 `URL_HASH SHA256=8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7` 和 `DOWNLOAD_EXTRACT_TIMESTAMP FALSE`。若显式路径不存在即报错，不回退联网。依赖存放在构建树。设置 `gtest_force_shared_crt=ON`、`BUILD_GMOCK=OFF`、`INSTALL_GTEST=OFF`，引入静态测试库。
- Qt 配置、平台或依赖下载及校验失败时停止并指出失败项，修正参数或提供已核对的归档后换新构建目录重试。不使用旧项目运行库、不设置永久 PATH、不自动改成关闭测试。运行或发现阶段缺失 DLL、插件或断言失败时保留失败退出码，核对同一 Qt 的 `bin` 和 `plugins/platforms` 后重跑两种配置。禁止仅以生成了工程文件或测试程序判定成功。

## 测试入口 · AC-03 至 AC-05

`tests/CMakeLists.txt` 对每个目标调用 `gtest_discover_tests`，使用 `DISCOVERY_MODE PRE_TEST`、`DISCOVERY_TIMEOUT 30`、`PROPERTIES TIMEOUT 30` 和下表的 `TEST_PREFIX`。测试可用显式前缀分组执行。所有测试只使用合成数据，不依赖程序常驻或用户目录。

| 目标及前缀 | 依赖与方法 |
| --- | --- |
| `motedeck_core_tests` / `core.` | `GTest::gtest_main`、core、ipc、services。按表逐项核对角色、创建与连接方向和单一档案，未知枚举及空档案无有效结果。 |
| `motedeck_buttons_tests` / `buttons.` | `GTest::gtest_main`、buttons。以独立期待表核对键名、数量、顺序和去重，不通过生产代码生成期望值。 |
| `motedeck_ui_tests` / `ui.` | `GTest::gtest`、ui。自定义 `main` 在创建唯一 `QApplication` 之前设置 `QT_QPA_PLATFORM=offscreen` 并初始化 GoogleTest，测试发现和执行均可离屏。验证实际平台、派生类元对象、固定窗口及显示关闭。无需 QtTest 模块。 |

实际命令、记录位置和分期见[任务清单](tasks.md)。无遥控器和真实输入依赖。四个进程的独立启动检查不证明 IPC、托盘或服务已经工作。
