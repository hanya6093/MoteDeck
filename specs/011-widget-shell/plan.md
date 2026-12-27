# 011 · 窗口外壳实施方案

设计版 3，A01 修订范围见[需求和验收标准](spec.md)、[任务清单](tasks.md)。路径未特别说明时相对 [apps/windows/motedeck-cpp](../../apps/windows/motedeck-cpp/)。接口名用于确定职责、输入与结果，新增 UI 类位于 `motedeck::ui`。实施前另做 A01-I 实物复核。

## 0. 基准与接入约束

- 逐项以 [002 的审查顺序](../002-client-architecture/plan.md)推进。明确区分 v0.4.9 源码、旧测试断言、本项设计和实际结果。当前 [004 窗口](../../apps/windows/motedeck-cpp/src/ui/main_window.h) 是带 `Q_OBJECT` 的 `QMainWindow`。[离屏测试](../../apps/windows/motedeck-cpp/tests/ui_tests.cpp) 直接默认构造、显示、关闭。保留该调用和断言。
- 本版以主工作区 [008 X、C1](../008-ui-resources/plan.md) 与 [009 X 第 7 节](../009-process-integration/plan.md) 为接线依据，原稿和本轮输入见[清单](tasks.md)。等待 008 A/B/C 及共用入口同版独立验证和主仓回归。A01-I 复核 `WidgetArguments`、`resources::text`、`TranslationSession`、`ThemeController`、`ResourceObserver`、QSS 选择器与重新 polish、静态资源初始化、提取与部署目标、测试入口、启动和清理顺序。出现公共接口或行为差异即暂停受影响接线并报告，先同步双方规格、独立复审。不能靠复制资源代码或改写上游测试消除差异。
- [005](../005-process-logging/plan.md) 和 009 不增加为基础 UI 库的代码依赖。保留 [Widget 共用入口](../../apps/windows/motedeck-cpp/src/app/widget_main.cpp) 的 `QtMessageGuard` 在应用外、`WidgetArguments` 在构造应用前且晚于应用析构、日志桥确认在资源前的次序。正式及 009 隔离映像复用同一 `motedeck_entry_widget`。004 的独立窗口检查保留，不恢复旧入口的退出定时器。
- GUI 线程持有窗口、子控件、动画、主题对象、焦点和状态机。工作线程只持不可变输入和明确所有权的读取源。信号连接用具名成员函数和接收对象上下文。线程间只送值，GUI 槽再核窗口、会话和请求是否有效。禁止阻塞式跨线程调用、嵌套事件循环、按进程查找窗口或让工作线程保留控件指针。
- 所有业务来源都在窗口外。仅接受已按 `chromecast-remote` 核实的视图投影，未选择也可显示。服务适配层从 [007 桌面字段](../007-config-compatibility/plan.md) 取品牌及关闭行为，按 [010 已发布版本](../010-config-transactions/plan.md) 过滤过期数据。011 不依赖 007/010 头文件，不持有可变配置树、地址、按键值或业务请求号。不自定义 Settings 报文。主体未就绪时不给出成功的业务事实。

## A. 首屏外观 · AC-01、AC-02、AC-13、AC-14

### 只读边界

`src/ui/shell/appearance_source.h/.cpp` 定义 `AppearanceSource::read() → AppearanceRead`。后者只有 `std::optional<int> mode` 和 `Loaded / NoRoot / MissingDirectory / MissingFile / MissingKey / Invalid / Access / Io / StartFailed / Cancelled / NotRequested`。仅 Loaded 携带原模式。无值交给 008 规范成 0，保留来源状态。失败不改变语言，不向用户增设提示。测试用独立临时根，正式入口不接收路径参数。

1. [旧程序](../../apps/windows/motedeck/src/motedeck/qt_settings_app.py) 将应用名设为 `MoteDeck`，未设置组织名。[Tokens](../../apps/windows/motedeck/src/motedeck/qml/Tokens.qml) 用 `AppConfigLocation/ui.ini`。本机 Qt 5.13.2 的 `qtbase/src/corelib/io/qstandardpaths_win.cpp` 中 GenericConfigLocation 和 AppConfigLocation 同用本地应用数据根，前者不附加组织和应用名。正式源的工作函数取得 `QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)`，仅接受非空绝对根，用 `QDir::filePath` 拼固定 `MoteDeck/ui.ini`。不改变 `QCoreApplication::applicationName()`，不查 Widget、漫游、当前目录、注册表或其他候选。不创建目录。抽出共用的 `readFromLocalRoot(root)`，测试只传临时根，空或相对根在拼接前失败。
2. `src/platform/windows/ui/appearance_file.cpp` 实现 Windows 只读打开。在工作线程用 `CreateFileW`、`GENERIC_READ`、`FILE_SHARE_READ`、`OPEN_EXISTING`，不取创建、写或删除权限。失败时立即保存 `GetLastError()`，不依赖错误文字或 `QFile::error`。本机 Qt 5.13.2 的 `qfsfileengine_win.cpp` 将不同打开错误统一报 OpenError。用独立的纯函数将保存的错误码映射至下表，观察方只拿枚举。用 RAII 管理已打开句柄。同一普通磁盘文件句柄上用 `GetFileInformationByHandle` 和 `ReadFile` 核对类型、读取字节数与文件大小，读错误优先于解析结果，不另开路径。生产源与临时根的真实读取都走此实现。

| 条件 | 状态 |
| --- | --- |
| 根提供者返回空或相对路径 | NoRoot，不发打开调用 |
| 已有绝对根但路径中间部分不存在，`ERROR_PATH_NOT_FOUND` | MissingDirectory |
| 产品目录存在而 `ui.ini` 缺失，`ERROR_FILE_NOT_FOUND` | MissingFile |
| `ERROR_ACCESS_DENIED`、`ERROR_SHARING_VIOLATION` 或 `ERROR_LOCK_VIOLATION` | Access |
| 其他打开错误、已打开的非普通文件、句柄检查失败、短读或读操作失败 | Io |
| 已读完整但无目标键，或结构或值非法 | 分别为 MissingKey、Invalid |

3. 为避免加载不相干的序列化设置，按旧版唯一写入的 INI 整数形式逐行读取字节。不解释 QVariant、列表或转义对象。接受起始 UTF-8 BOM、LF/CRLF、末行无换行、空行、行首分号注释和等号两侧 ASCII 空白。按节名 `[appearance]`、键名 `themeMode` 精确匹配，其他节及其他键跳过。只接受一个有效项和单字节十进制 `0`、`1`、`2`。目标重复、空值、非整数、越界、截断节名、嵌入 NUL 或目标节内非键值行均归 Invalid。含糊时使用 008 的无值语义，绝不自动修复。读取至文件结束，区分读错误，不将部分结果上报为成功。只保留当前行和候选值，超长行分段跳过非目标内容，不能用截断的合法前缀判有效。旧版生成的三种实际格式在独立临时根以 Qt INI 写入后回读核对。T04d 再按同一目录和键另审写入、保留未知项及失败回滚。
4. Windows 路径查询、打开和全程读取都在工作线程。生产仅使用固定工厂。测试替换根提供者或整个源，不能依靠改动用户的 `LOCALAPPDATA` 做隔离。本步无写 API、文件监听或配置迁移。

### 共享的启动、首次显示和清理

**仅复用准入后的 UI 路径。** `motedeck_ui` 的 `src/ui/shell/shell_startup.h/.cpp` 提供 GUI 线程对象 `ShellStartup`，直接拥有 008 的 `ThemeController`、`MainWindow` 及后续同步器。宿主发起 `start(intent)` 本身就是本轮准入。启动器没有译者、`ready` 连接或翻译启停权限，不接进程状态，也不要求 009 暴露私有 `session_` 或译本结果。输入含应用、样式源和只提供窗口依赖、初始状态及展示核准的 `WindowSetup`。所有者保留这些依赖至清理完成。正式程序内固定 `HiddenIdle`，不能通过参数或环境改变。仅 V1、F 在本项传 `Present`，加入独占外观源、启动器和独立读任务接收者。正式显示及后台请求归 T04c，不能让 009 的同步入口等待后续显示。

#### 正式及隔离 Widget 的唯一准入和退出

1. [TranslationRoleResources](../../apps/windows/motedeck-cpp/src/app/process/translation_preparation.cpp) 是本角色唯一译者所有者。桥确认后由 `beginPreparation` 建立一个 Widget 会话，连接、启动一次，原转送器只锁存资源就绪。[EntryHost](../../apps/windows/motedeck-cpp/src/app/process/entry_host.cpp) 在准备返回、非忙、未停、资源已就绪且本轮工作槽满足准入时才调用一次 `WidgetResources::initialize()`。英文和提交前拒绝无待收槽。若已受理，还须消费成功交付的回收确认。两者只到其一不能创建主题、读偏好、建窗或受理上下文。已正常交付的读取异常允许按 008 回退。交付失败即使已先收到 `ready` 也禁止初始化，保留 009 的失败裁决。启动器无权越过该检查。
2. **同步建好隐藏窗口。** `initialize()` 内首次创建启动器，直接调用 `start(HiddenIdle)`。外观为 `NotRequested`，不创建偏好根提供者、读取源、任务或轮询定时器。当前调用栈内走下述共同装配，取回 `HiddenReady` 和非空、已装配且仍隐藏的窗口，才返回 `RoleInitialization{true, window, state, makeWidgetQuery}`，state 取实测宽高、隐藏及无边框标志。保留同一窗口到 `releaseConsumers()`。构造异常、拒绝、取消或装配不完整先清理局部对象，返回 `{false}`，指针、查询工厂均为空。不能排队补建、等待信号、处理嵌套事件或返回待定成功。原 `initializeRole` 仍复查全局停止，决定是否发布角色就绪和接受上下文。若初始化期间宿主锁存停止，原宿主抑制进程就绪并回收已建对象。仅 `Idle` 由它安排空闲关闭，`Attach` 保留原查询路径。
3. **原路清理。** 准入前停止由 009 撤销转送、停会话、收完已受理槽，未建启动器的消费者释放为空操作。已尝试初始化由原 `release()` 在 GUI 线程调用 `releaseConsumers()`，先停启动器、解除同步和窗口连接、销毁窗口和主题，再由基类幂等取消准备并销毁译者及观察者。管理线程收回译本工作、主循环或退出后的收尾调度、失败退出码、解绑桥和关日志均按 009 X。只清理已取得的对象一次，禁止 011 再停译者、再起退出调度或以消费者释放成功覆盖交付失败。

#### 共同装配与显示

- `start` 只接受 Idle 一次。隐藏同步返回终态。显示缺必要依赖直接失败，有效提交走读取，返回 Pending，读结果或未启动的退化由 GUI 队列续办。每轮 `outcome()` 仅含外观读取、有效主题、阶段和 `Pending / HiddenReady / Shown / Failed / Cancelled`。翻译实际结果由各自宿主留存。隐藏无异步完成信号。显示终结成功或失败仅通知一次，已在返回前同步失败者只看返回值。提前停止只可查 Cancelled，不补发 `completed()`。重复开始被拒且不改原结果。`window()` 只借用已交付且仍存活的窗口。
- 两条路径在 GUI 线程调用同一具名 `assembleWindow`。复核未停止后才构造主题，首次只调用一次 `applyMode(mode)`，以 `current()` 核对实际结果，包括首次失败保留 Qt 默认。由 `WindowSetup::acceptPresentation` 核准，正式允许正常回退。再构造一次隐藏窗口。B 接入品牌与主题同步，C 起为 Present 绑定所有者，D 起挂工厂和初值，E 按需附占用端口。未交付部分不设伪实现。隐藏至此返回。Present 核准后只在这里首次 `show()`，核可见才报 Shown。依赖失效、拒绝、异常、装配失败或未显示均清理未交付对象，返回 Failed 和阶段，不发布成功。
- `stop()` 幂等。先封闭本代续办和信号、停 UI 定时器。每次跨出构造、调用或同步回调都复核代次和停止位。重入停止先锁存，退回安全调用边界再按上文逆序销毁，不继续下一步。完成前取消作废未交付结果，完成后停止不重报。不得因销窗取消下述读任务的回收监听。

#### Present 外观任务的接收和收尾

1. `src/ui/shell/appearance_read_task.*` 提供一次性的 `AppearanceReadTask`。**宿主持有，寿命覆盖启动器。** 009 的 `StartupSlot` 已专用于译本，外观完全不使用该槽或其管理线程。GUI 在发起任何读取前准备好接收对象、完成记录和独立收尾定时器。一次性将具名工作函数、独占 `ReadLauncher`、`AppearanceSource` 和结果存储交给接收线程（`std::thread`）。成功创建即受理，之后不撤回、不重投，收尾所需存储均已备好。线程创建失败没有读任务，返回 StartFailed。V1 可替换本地线程工厂，在创建前抛错。测试只用临时根或受控源，不回落真实根。
2. **只有接收线程取得真实 future。** 它调用 `ReadLauncher::launch(unique_ptr<AppearanceSource>)`。标准启动器用 `std::async(std::launch::async, readAppearance, ...)`。抛出、无效或 `wait_for(0)` 返回 `deferred` 都是 StartFailed，不调用 `get` 或 `wait`，不得执行延迟函数。有效异步任务由接收线程 `get` 一次，源读取或取值异常为 Io，其他情况保留读取结果。两类失败都交无值模式。工作函数只捕获源和值，最后一份真实 future、源和句柄在后台释放。GUI 不持有真实 future，停止路径不需要再创建回收线程。
3. 宿主的具名定时槽只做零时检查。Windows 适配在 `src/platform/windows/ui/`，按现有入口方式对线程原生句柄调用 `WaitForSingleObject(handle, 0)`，仅已终止时一次 `join`、读取最终值并确认收回。未终止继续调度，检查异常报告收尾失败，不能伪造完成、分离线程或丢弃所有者。收回后才向同代仍活动的启动器排队交值。停止先使交付无效，已受理任务仍由原接收者收到底。未结束的线程、future、源不得在 GUI 线程同步等待或析构，晚到只记回收，不碰窗口、主题或已失效的接收对象。

#### V1 与 F 的独立宿主

- `tests/ui/standalone_widget_session.*` 是 V1 和 F 共用的测试代码，均不链接 009 宿主。每轮只持一个真实 008 Widget 会话，先连具名槽再 `start`。真实 `ready` 只锁存本轮 `outcome()`。中文由测试侧 `CatalogLoader` 适配器以独立接收线程调用 008 的实际加载器，按上述线程归属收回原任务，将完整结果经 promise 交付，008 会话只接其代理 future。提交前失败返回无效任务，英文无任务。已受理时先完成交付或锁存失败并释放未兑现的 promise，再确认线程结束。早停也要完成该过程。正常读错误按 008 回退，交付失败不能准入。该适配器仅用于控制时序和非阻塞收尾，不代替对 009 实际共用入口的 VX 验证。
- GUI 同时核本轮 Ready、无待收译本任务或已成功交付并收回、未停、尚未进入，才调用一次共享启动器。F 在此先核语言与译本完整性，降级即退出 13。V1 可观察受控回退。两者均不在译者信号栈内启动、析构或自行调主题、建窗和显示。
- 停止、失败、宿主确认结束或主循环提前返回都进入同一收尾。F 正常关闭要先完成迟到回执自检。先封闭准入、断开转送，完成 UI 停止与消费者销毁，再由独立宿主停译者一次。译者未就绪时可立即取消，安装重入等原调用退栈。宿主保留译者、接收者、观察者和临时根，继续收回各已受理任务。即使 `ready` 已到、取消已报或译者持有的代理已失效，也不能跳过回收。主循环仍在则由其调度。已返回时仅在应用对象存活期按 009 `takeResult` 的做法，在顶层用 `QEventLoop::processEvents` 排除用户输入及套接字通知、等候下一事件，直至同一收尾定时器确认完毕。禁止在槽内泵事件、嵌套循环或等待工作。
- 线程收回、代理已可终结和回调退栈后，在应用线程析构原译者，释放 008 的进程占用，再销毁接收对象、核对清理和临时根。到此才能报告本轮结束或用全新宿主、会话、源及代次重试。V1 在同一 QApplication 下串行各轮，按 008 夹具恢复字体和应用样式再开新轮。F 清理后退出，重试使用新进程。C 的失主换窗仅复用 `assembleWindow` 的建窗和挂载步骤，沿用活动译者和有效主题，不重跑整轮启动。

A 仅验这条路径和窗口当时已有能力。B、C、D、E 在同一装配入口逐项追加生产接线，复跑 V1 与 009 VX。默认直接构造只保留给 004 的独立窗口用例。

## B. 窗口、品牌及标题栏 · AC-03、AC-04、AC-13、AC-14

### 固定布局

扩展 `src/ui/main_window.h/.cpp`。保留公开默认构造。外壳以 `setCentralWidget` 设置 `clientShell`，水平布局左列和右列，右侧垂直布局标题及内容。除下表外边距、间距均为 0，清除框架、菜单及停靠区的默认空隙，不调用会隐式创建状态栏的访问器。主窗口 `setFixedSize(880, 660)`，固定子区不向上传递业务页的最小尺寸。子容器使用固定宿主、`QSizePolicy::Ignored`、`QLayout::SetNoConstraint` 和父区裁剪。真实页面须在自身范围内布局或滚动，不允许借裁剪掩盖业务文本溢出。

按 [main.qml 第 1020–1445 行](../../apps/windows/motedeck/src/motedeck/qml/main.qml) 和 Tokens 计算。表中 `x,y,w,h` 是相对整窗的半开区域，边界用 `mapTo` 核对。保留旧版对象名以便检查。用布局管理普通子控件，叠放元素锚定到父控件的实际矩形。

| 控件 | 位置和呈现 |
| --- | --- |
| `clientShell`、`navigationBar` | `0,0,880,660` 和 `0,0,72,660`。侧栏底色为 sidebar，右侧 1 宽分隔在 x=71 内部，贯通全高，使用 border。按旧版层级允许导航 hover 覆盖这条线，不额外扣宽。 |
| `appLogo`、电量位 | 标志 `24,24,24,24`，等比、平滑、随屏幕像素比绘制。底部保留 `18,600,36,36`，距底 24。电量组件由 T04d 装入。未装或不可用时空白，无占位符、焦点和点击。 |
| `titleBar`、`titleWordmark` | `72,0,808,72`，底色为 background。字标左缘 x=92、中心线 y=36，按 784∶130 等比绘制，高 10.5，宽约 63.32，使用 textSecondary。整数宿主覆盖整个浮点绘制框。可访问名 `MoteDeck`，鼠标事件穿透给拖动区。 |
| `titleBarDragArea` | `72,0,706,72`，右端不含 x=778。除它外不把整个顶栏当拖动区。 |
| `minimizeWindowButton`、`closeWindowButton` | `778,20,40,32`、`820,20,40,32`，中间 2、右留 20。圆角 8、居中 16 像素线图，普通字色 textSecondary，悬停底 hover，按下底 borderStrong。关闭悬停含按下为 `#c42b1c`、白图。底色过渡 80 ms。仅这两个按钮。 |
| `contentArea`、`pageHost` | `72,72,808,588`，上、左、右、下分别留 0、20、28、24，得到 `92,72,760,564`。不加标题分隔、页签行或页脚。D 填满内页，保持右下角 x=852、y=636 为不含端点。 |

保留给页面的挂载约定。电量位和内容区锚点由具名访问器返回非拥有引用。独立的全窗浮层区平时隐藏且不接收事件。T04d 的配置警告在内容区内 x=20、y=12、宽 760。T04e 的临时反馈以窗口 x=476、y=620 为中心、高 26，不占版面，切页时由 `pageChanged` 使之消失。后续整窗导入层在反馈和页面弹层之上。以上保留位置不创建假消息或常驻遮罩。

### 素材、文字与样式

1. 原生窗口标题依据 [product_identity.py](../../apps/windows/motedeck/src/motedeck/product_identity.py) 与 [VERSION](../../apps/windows/motedeck/src/motedeck/VERSION) 为 `MoteDeck 0.4.9`。作为本次对照的固定产品名和版本常量集中定义，后续发布版本变化交发布规格，不能从进程角色、当前目录或运行时旧文件取得标题。字标不带版本。`src/ui/shell/shell_text.h` 内用固定上下文 `MoteDeckShell` 和英文源词，最小化 `Minimize`、关闭 `Close`、品牌请求 `Choose icon` 对应“最小化”“关闭”“选择图标”。不增加可见标签或帮助气泡。D 直接调用 008 的 `resources::text::device/buttons/voice`。E 同上下文补词，见 E。
2. `ShellBrand` 只接受当前视图的可选整数，1 为 MoteDeck 经典，其余为 Milo。点击按旧 [BrandIconDialog](../../apps/windows/motedeck/src/motedeck/qml/BrandIconDialog.qml) 发送一次 `brandSelectionRequested()`，不在此改图、改配置或落盘。左键在标志内按下并在内松开才发送，手形光标、悬停 80 ms 变至 0.8 不透明度，离开回 1。图标仅随新视图或有效主题刷新，锁定时无响应。
3. 复用 [四份原标志](../../apps/windows/motedeck/src/motedeck/qml/assets/)、[字标](../../apps/windows/motedeck/src/motedeck/qml/MoteDeckWordmark.qml)、[线图](../../apps/windows/motedeck/src/motedeck/qml/SvgIcon.qml)。在 `shell_art.h/.cpp` 中按原坐标移植为静态路径数据和 `QPainterPath`，注释标明对应文件与归属，无 QML 解析或运行时 SVG 依赖。字标使用 winding 填充，按子路径保留孔洞。标志用 1024 方形视口，Milo 深色去底板，保留脸和手的黑白分层。经典两态使用原路径、旋转中心、胶囊和相应填色。线图以 20 方形视口、1.5 宽、圆头圆角绘制 `min / close / link / keys / mic`。在逻辑坐标抗锯齿绘制，避免重复乘缩放系数。
4. [旧窗口图标](../../apps/windows/motedeck/src/motedeck/assets/icons/) 用 `remote-mic.ico` 和 `remote-mic-classic.ico`，不用托盘状态图。新增 `resources/motedeck_shell.qrc` 仅通过相对引用嵌入这两个原件，别名 `:/shell/milo.ico`、`:/shell/classic.ico`。在全局具名函数调用 `Q_INIT_RESOURCE(motedeck_shell)` 一次，显式引用静态库资源。两个原件均含 16、20、24、32、40、48、64、128、256 的 PNG。使用 `ShellIconSource::read(ShellBrand)`，正式实现只读上述别名。测试只替换资源字节，沿用真实解码和设置路径。核对 ICO 头、9 项目录、大小与偏移不溢出、尺寸（0 代表 256）、PNG 签名和解码后大小，使用 QtGui 内建 PNG 解码与 `QIcon::addPixmap`。不通过文件后缀引入 qico 插件。成功后在 GUI 线程设置应用及窗口图标。异常保留上一完整图标，首次保留系统默认，固定状态回报。切换时不写快捷方式或系统图标缓存。静态线图与字标缺失属交付失败，资源检查阻止验收。
5. 通用外观只在 008 三份 `resources/styles/*.qss` 中扩展，使用 `mdRole` 等专用属性区分 shell、sidebar、divider、wordmark、titleMinimize、titleClose、brand、nav 和 indicator。普通样式不受影响，QSS 摘要仍由 008 生成。对需要动画或线条绘制的专用控件，主题表经 `qproperty-` 指定固定色对，控件有对应 `Q_PROPERTY(QColor ...)`。Qt 5 不在伪状态里更新这些属性，状态插值由具名事件和动画驱动。用表中颜色和 008 C3 令牌，专用图形以外的按钮和焦点边线由共享 QSS 负责，避免 QSS 和绘制重复输出同一层。初次样式未加载以当前 Qt 调色板默认色和布局几何绘制。有效主题更新后重取属性、重绘，不能重建页面或覆盖失败时保留的外观。

### 有效外观怎样到达已显示窗口

在 `motedeck_ui` 增加 `ShellThemeSync`，由启动器随窗口持有，先于窗口解除连接。借用 008 控制器，不扩展 008 API，不从 `ResourceObserver` 回调查询或改动会话。以下是唯一同步路径。

1. B 的两份主题表在外壳专用选择器上分别赋 `qproperty-mdShellTone: 1` 与 `2`，默认 0。`MainWindow` 以带 WRITE 的 `Q_PROPERTY(int mdShellTone ...)` 接收。`assembleWindow` 在首次显示前绑定同步器、执行 `ensurePolished()` 并调用一次 `syncEffective()`。采用 008 已完成的 `current().effective`（字段名按 A01-I 复核），不使用未来请求值。Light、Dark 核对主题标记，QtDefault 只按实际活动窗口调色板及 008 明暗公式决定图形，不能装入半份主题。B 先绘制对应标志，C 在 HWND 附着时立刻取得同一值。
2. 属性 setter 和窗口 StyleChange 仅请求一次合并的 GUI 队列同步，不在 polish 内查询未完成的 008 结果。另监听应用 `paletteChanged`，与控制器同属 GUI 线程，排队时绑定同步器上下文。在样式应用返回后统一重读最终结果并去重。一次更新前连续收到多个信号只按最新结果刷新。成功或由失败恢复的样式重装会重新 polish，setter 即使同值也请求同步。上层显式外观变化和同值重试统一经 `ShellThemeSync::applyMode` 委托 008，返回后立即同步，避免依赖通知必达。系统跟随仍完全由 008 负责。不能要求调用者再刷新窗口。
3. 新明暗实际不同才切换标志、`update()` 并在已附着时更新原生属性 20。KeptPrevious 保留现有结果，KeptDefault 沿用 Qt 实际底色。换柄后即使明暗相同也初始化装饰。固定模式下的系统变化不得改变明暗。换肤和回退不改变品牌选择、布局或焦点。V2 和 V3 由真实控制器接收调色板信号、失败后同值恢复，不直接调用同步槽。B04 只验标志、图标、按钮外观和品牌请求，C04 补核装饰及图形失败后两个按钮实际动作，D04 增加忙锁及页面往返。

## C. 原生窗口与意图 · AC-04 至 AC-06、AC-13、AC-14

### Win32 边界

`src/ui/shell/window_chrome.h` 的 `WindowChrome` 是实际窗口和测试共用的决策类。`attach / updateAppearance / beginMove / handleMessage / detach` 在 `src/platform/windows/ui/window_chrome.cpp` 实现，只编入 `motedeck_ui`。不替换该类。测试只替换它使用的 `WindowSystemCalls`，接口限于查窗口和菜单有效性、取得和释放捕获、投递一条消息、设置单项 DWM 属性和刷新非客户区。生产逐一调用 Win32，记录器只提供调用返回值和按序参数，不能判断消息、计算尺寸或选择移动命令。离屏默认不附着 HWND。V3 用合成 HWND 调用同一决策实现，测试注入的记录器不访问 Windows。原生适配不拥有窗口，操作返回 `Applied / Unsupported / Failed` 与适用的数值错误码。

- Widget 和相应测试进程在 QApplication 前一致启用 Qt 5 的 `AA_EnableHighDpiScaling`、`AA_UseHighDpiPixmaps`，保留 008 的参数过滤。尺寸与布局完全使用 Qt 逻辑坐标。原生跟踪尺寸换算使用当前窗口的实际 Qt devicePixelRatio，若系统 DPI 与 Qt 5 取整结果不等，分别记录，不对同一值二次缩放。旧实现用当前窗口 DPI，在 100% 等比例桌面先对照，多屏非整数比例另做第二阶段记录。
- 固定 `Qt::Window | Qt::FramelessWindowHint`，显式允许系统菜单、最小化和关闭，排除最大化。仅实际显示前取得本窗有效 HWND。`WinIdChange` 先解除旧关联，在新句柄有效且窗口仍需展示时重绑。处理销毁时不调 `winId()` 重新创建。通过 Qt 5.13 的 `MainWindow::nativeEvent(const QByteArray&, void*, long*)` 将类型、MSG、结果指针和当前 DPR 转交 `handleMessage`。只有 `windows_generic_MSG`、结果和 MSG 指针有效、当前附着的 HWND 相同且有效才继续。无效参数、其他窗口和无关消息返回 false，结果和输入结构不变。无全局钩子。
- 维持无边框满客户区，按[旧原生行为](../../apps/windows/motedeck/src/motedeck/window_chrome_windows.py) 仅拦截 wParam 非零且 lParam 有效的 `WM_NCCALCSIZE`，返回 true、结果 0，固定窗 `WM_NCHITTEST` 返回 true、结果 `HTCLIENT`。`WM_GETMINMAXINFO` 仅在 lParam 指向有效 `MINMAXINFO` 且 DPR 有限为正时，将两项 TrackSize 均设为 `qRound(880 × DPR), qRound(660 × DPR)`，其余字段不动，返回 true、结果 0。`WM_SYSCOMMAND` 按 `wParam & 0xfff0` 比较，仅拒绝 `SC_MAXIMIZE`、`SC_SIZE`，返回 true、结果 0，保留移动、最小化、恢复和关闭。防止系统状态仍进入最大化时在 GUI 线程排队恢复正常固定尺寸，去重、防止恢复循环。不改其他窗口样式。初始化后必要时以 `SWP_FRAMECHANGED` 和不移动、不缩放、不激活、不改 Z 序重算非客户区。
- 系统可用时按原装饰请求 DWM 属性 33（值 2，系统圆角）、20（实际明暗）。有效主题切换重新请求明暗。取不到接口或返回失败时仍用可用的无边框固定窗口，不画额外边框、阴影或伪标题，不反复尝试。Qt 默认样式时从实际窗口调色板确定装饰明暗。每次换句柄重新核对。系统装饰按平台能力记录。
- 本机 Qt 5.13.2 的公开 `QWindow` 无 `startSystemMove()`。参照 `qtbase/src/plugins/platforms/windows/qwindowswindow.cpp`，只有 `titleBarDragArea` 的左键 MouseButtonPress 调用一次 `beginMove`。单独覆写 `mouseDoubleClickEvent` 并 accept，不能调用 QWidget 默认实现（`qwidget.cpp` 会转调 mousePressEvent）。松开不再投递。检查当前 HWND 和系统菜单。无捕获可继续，本窗持有时只释放一次，若捕获在其他窗口或释放失败则终止此次移动。复核仍为同一附着后只投递一次 `PostMessageW(hwnd, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0)`，返回失败不自动重试或模拟移动。下一次新按下可重试。标题按钮仅有效 clicked 生效，越界松开、右键与键盘重复无额外意图。

### 生命周期入口

`MainWindow` 默认无业务所有者，沿用 004 的普通关闭。`bindLifecycle(WindowOwner&)` 在首次显示前完成一次性托管注册。`WindowOwner` 是 GUI 线程 QObject，窗口用 `QPointer` 借用。其 `requestClose(CloseTicket)` 返回 `Accepted / Rejected`，只表示是否接单，不能当作退出确认。同步返回 Rejected 按失败恢复，已投递的同票据回包一律失效。托管标记不会因拥有者消失自动退回普通关闭。从 C 起 A 的 Present 装配必须先绑定，覆盖 V1、F 和后续 T04c。所有者负责外部策略、工作安排、隐藏或退出确认。窗口不读取 `close_behavior`。标题关闭调用 `close()`，系统关闭和 Alt+F4 同归 `closeEvent`。

| 事件 | 动作与恢复 |
| --- | --- |
| 最小化、隐藏 | `showMinimized()`。在 `WindowStateChange` 与 `hideEvent` 合并同一次可见到不可见的变化，初始隐藏不通知。按旧版通知所有者结束持续检测。最小化本身不停止普通接收、不触发草稿移交和关闭。实际隐藏或退出前必须由 T04c/T04f 提前处理所有临时占用，事后通知不代替提前确认。 |
| 恢复 | `restoreWindow()` 对隐藏或最小化调用 `showNormal()`，随后 `raise()`、`activateWindow()`，向所属控制器发一次状态刷新请求。从任务栏手动恢复时，在 `WindowStateChange` 观察最小化位清除后同样刷新。每轮最小化发一个恢复标记，两路径择先消费，防止 showNormal 上报两次。对原本未最小化的显式恢复请求仍各刷新一次。在前台时不重建。激活受系统限制，记录实际结果。只恢复当前页或其现存模态层，不发起重新连接或触发首次恢复。 |
| 首次托管关闭 | 当场 ignore，先保存新 `CloseTicket`、置关闭待定，撤销任何待切页意图，再通知所有者 `requestClose(ticket)`。关闭票据为本次窗口创建的独占身份，见 E。重复关闭仍 ignore 且不重发。保存中也转交所有者决定等待，不直接退出。 |
| 结果 | 所有者经 GUI 队列回送 `finishClose(ticket, Confirmed / Cancelled / Failed)`。仅当前待定票据有效。取消或失败留在原窗口并恢复可用入口。只在收到 Confirmed 时以单次许可再次 `close()`，在事件内消耗许可并 accept，防止同步递归或重复通知。所有者消失、投递被拒或确认撤销均不得当作成功，清待定并留窗，由上层恢复操作。未确定结果由 T04c/T04f 的确认预算收敛，窗口不设擅自同意的超时。 |
| 释放 | 先停止接收意图、清理票据和定时器、断开外部通知，解除原生关联，然后销毁页面和窗口。托管窗口关闭不直接 `quit`、`delete this` 或清理后台。由组装者禁用最后窗口自动退出并在正确的生命周期结束后退出应用。 |

### 需要更换窗口的情况

每窗一代，绑定成功的 WindowOwner、D 的 PageFactory、E 的 InputCleanupPort 均不得原窗替换。未配置业务端口的空槽只适用于从未接过对应功能的情况。以下判定逐项随 C、D、E 落地。

- **同窗可恢复。** 活着的所有者拒绝、取消或报告失败，清当前关闭票据和本地关闭锁。工厂尚在但本次创建失败，清本次准备。占用端口暂时 Unknown 或清理失败，保留真实占用并按 E 提示。依赖恢复后需新的用户意图。只撤销本操作的限制，不覆盖其他忙锁，不复用前次确认。
- **永久失效。** 窗口监听每个已绑定对象的 `destroyed`。任一销毁、明确换实体或所有者通知失效，同步调用幂等 `invalidateSession()`。先切换至 Retained，废弃本代标记、关闭票据、许可和本地关闭锁，撤销 E 意图和定时器，清理 D 的激活状态。随后断开旧外部信号及页内引导，撤下临时阻挡和已失效提示，不恢复激活。以独立的失效状态冻结原视图和草稿，不向新来源暴露旧页面。已排队事件在接收端再验本代身份，失效回包不清锁、不改稿、不关窗、不重显。托管关闭继续 ignore。旧窗不向已失效对象重试。
- **恢复所有权。** 启动器独立于各被借用方，接收一次 `sessionRetained`。T04c/f 在应用层完成原稿移交或明确处置、在途占用和退出裁决后，才能就该保留实例交付 `releaseRetained(generation, disposition)`。generation 指原窗口的不可复用身份，区别于已作废的操作票据。无未完成编辑且无占用也须明确确认。缺失、过期或不确定结果继续留窗。确认后启动器销毁旧窗并清空其连接，保持唯一译者和主题会话。新实例使用新的 Setup、窗口及代次，从 A 的 `assembleWindow` 在有效本地资源下重新装配，不重复启动译者或混用旧依赖，原始关闭请求不继承。若需结束，按 A 收尾。新建失败返回失败，任何暂存稿仍由上层处置。此交接仅是本地宿主契约，测试用合成裁决，真实数据交接另验。

## D. 导航、容器及焦点 · AC-03、AC-04、AC-06 至 AC-10、AC-13、AC-14

### 结构与视觉

`src/ui/shell/navigation_rail.h/.cpp` 提供 `NavigationRail` 和三个非自锁 `QPushButton` 子类。`src/ui/shell/page_host.h/.cpp` 封装 `QStackedWidget`。仅 `MainWindow::requestPage(int)` 可发起普通切页，唯一提交函数更新 `PageId { Device = 0, Buttons = 1 }`。不将 2 转为 PageId。外部只读 `currentPage()`、监听 `pageChanged(PageId)`，不公开可写索引、按钮组或堆栈。设备页的 `openButtonsRequested` 转到同一请求函数。D 先交付无占用时的提交和锁定，E 在此函数接入检查，禁止另开直接切换路径。

| 旧对象 | 窗口坐标 | 图标、取词与状态 |
| --- | --- | --- |
| `deviceTabButton` | `0,64,72,56` | `link`、Device / 设备，首次选中 |
| `mappingTabButton` | `0,124,72,56` | `keys`、Buttons / 按键 |
| `voiceTabButton` | `0,184,72,56` | `mic`、Voice / 语音，常显，`setEnabled(false)` 和 `Qt::NoFocus`，无快捷键或请求连接 |
| `navigationIndicator` | x=0，y 为 76 或 136，宽 3、高 32 | 唯一，右上右下半径 3，强调色，在按钮上方且鼠标穿透，不独占布局宽度 |

- 使用 008 的 `mdRole=nav`、`mdCurrent`、`mdKeyboardFocus` 和实际图标导航的 `mdShellNav=true`，保留文本样例。关闭 checkable、autoExclusive、autoDefault 和 autoRepeat。按钮文本和可访问名取同一译文。只允许具名槽接收经下述规则筛选的 `pressed`，无 clicked、released 或 toggled 切页连接，无数字、字母和方向键切页快捷方式。
- **一次按下。** 导航子类记录本次初始左按或非重复 Space 事件的分发范围。仅在命中且启用时由基类处理该次 press，初次 `pressed` 进入槽先消费本次许可再请求，不以是否切换成功重置。保持至对应物理松开。移动时仍可由基类更新按下外观，但在调用其 `mouseMoveEvent` 期间屏蔽业务激活，不接受移出再入产生的第二次 `pressed`（Qt 5 `qabstractbutton.cpp` 第 1020–1035 行）。越界松开、失焦、取消捕获、失活、禁用、隐藏均结束本轮、清 down 和许可。取消后残留移动、松开不能重新授权。仅新按下开始下一轮。双击事件不转发为新的导航请求，Space 的自动重复按下和松开均忽略。
- **无障碍。** 非鼠标或键盘分发期间、没有在途物理按下时，Qt 5 `QAccessibleButton::doAction(pressAction)` 的 `animateClick()` 和合法 `click()` 各以实际发出的单次 pressed 进入同一请求检查，不在延时 release、clicked 补发。禁用、等待和模态时该入口同样受阻。不得用全局鼠标状态代替分发来源。
- 参照 [NavButton](../../apps/windows/motedeck/src/motedeck/qml/NavButton.qml) 将图标和文字居中排成 20 + 4 + 14 的一列，顶部留 9。文字 11 px，当前 DemiBold、其余 Normal。图文同步使用强调或弱文，禁用用 disabledText。悬停底覆盖完整 72 × 56，动画 80 ms，无按下位移。禁用不显示悬停、按下、选中、焦点或播放动画。焦点沿用 008 强调细线，不改几何。自绘图文时保留真实按钮语义并抑制重复默认文本，普通边框和焦点样式复用 QSS。
- 首帧直接置于目标位置。成功切换时竖条由当前显示位置到目标，260 ms、OutCubic。当前新图标按原子路径累计长度由 0 描至 1，520 ms、InOutCubic，用圆头圆角，不能跨子路径连线。Qt 5 用按长度截取线段和弧段的方式，不能调用后续 Qt 版本的路径裁剪 API。旧图标恢复完整。快速往返中止旧动画、以当时位置为下一起点。每个通道至多一个动画，结束不改页或重发动作。主题变化保持进度并更新颜色，销毁取消。无整页滑动动画。

### 页面挂载和初始恢复

1. `pageHost` 内是零边距、`NoFrame` 的 `pageStack`，一开始就插入两个 QWidget 挂载容器，顺序固定为 device 和 buttons。默认无内容时两槽为空且有效。不画页面标题、示例文字或临时按钮。页面自有内容同槽同尺寸。只向组装者提供一次 `initializePages(PageFactory&, InitialPage)`，在显示前完成。未接入业务的骨架保留空槽。测试可注入合成页，正式工厂后续由 T04d/e 提供。
2. `PageFactory` 是可弱引用的 GUI 对象，按 PageId 返回在 GUI 线程新建、未显示、未挂父级的 `ShellPage` 独占对象，成功后由对应槽设置父对象、加入布局并接管所有权。失败清理未挂载对象，工厂代码不能现场改栈或打开窗口。`ShellPage` 是 QWidget，暴露 `firstFocusItem() / lastFocusItem()`、页内引导信号及 E 的本地交互方法。首建 device，buttons 在第一次允许进入时创建，成功即复用。请求因锁定、语音或无效值被拦截不建页。工厂失效、空返回、页标识或线程错误均不得发布目标。设备首建失败返回初始化失败且不显示空业务页。已绑定工厂销毁按 C 永久失效处理。存活工厂的按键首建失败返回 `PageUnavailable`，保持设备页，下一次有效请求重新创建。生命周期由槽持有，严禁销毁后依赖旧指针。
3. T04f 先核实同实体同版本再给 `InitialPage`。原始页号只在未显示且未处理过初值时接受，0 或无值为设备，1 为按键，2、负值和未知值归设备。按键初建失败退到已建设备并明确回报未恢复，保留上层暂存，不据此清除草稿。初值只接受可选的普通键选中标识，适配层先按现有 14 键白名单过滤，`mic`、其他键和非按键页清空。`InitialPage` 携带整数 `rawIndex` 和可选普通键 ID。仅当目标是按键页、ID 非空且不等于 `mic`，才调用 `PageFactory::isOrdinaryButton(id)` 做白名单确认。已挂载页只接收核准后的 `restoreSelection(optionalId)`，空值清除过期选择。禁止把映射动作、语音设置或原始草稿传给导航。重开一个已显示的窗口只走 C，不重放初始化。初始恢复不执行离页动作或触发自动保存。
4. `ShellLocks` 是 GUI 线程按当前会话提交的完整本地值，含 `settingsSaveBusy / exitCommitInProgress / applicationExitInProgress / configurationReadOnly`。前三者任一为真时禁用侧栏和页栈，标题区仍按 C 处理。只读仅禁用按键内容，不禁用两个普通导航项或设备页。具体编辑控件由各页保留自身禁用原因。解除时只恢复上层容器，不遍历子控件强制启用。E 的临时保护单独叠加。主题变化不能改变锁。外部状态变更先经所有者校验代次，晚到旧值不刷新。
5. 统一提交在 GUI 线程单次完成。先保证目标内容可用，再执行 E 的离页动作。用提交中标记屏蔽同步重入，设置栈、当前值、两个 `mdCurrent` 和竖条目标，按 008 的重新 polish 机制刷新。调用目标恢复动作、修正焦点后通知一次 `pageChanged`。订阅者只见完整结果。禁止从 `currentChanged` 反向触发请求。异常或取消时保留原选中，禁止先移动竖条再回滚。

### 焦点路径

按原页的 `backTabTarget / tabTarget` 接线，在前两阶段移除禁用语音的焦点停靠点。首次键盘进入外壳从设备导航开始，导航之间用 Tab 只移动焦点。正向为设备 → 按键 → 当前页首个可聚焦项 → 页内原有顺序 → 末项 → 设备，反向完全逆行。没有可用页面项时两导航互相循环。品牌和装饰不占 Tab 顺序。标题按钮保留鼠标和可访问动作，不插在按键与页面首项之间。鼠标激活不画键盘焦点线，按键切页保留触发按钮焦点。页内引导导致原焦点被隐藏时移到目标导航。只读、忙或当前焦点失效时选择同页可用边界，不能将焦点送入隐藏页。

Qt 5.13.2 的 `qapplication.cpp` 在真实鼠标分发时先检查目标及祖先的 ClickFocus，`qlineedit.cpp` 失焦会清选区且可发 `editingFinished`。B 起品牌、标题按钮、拖动区及外壳祖先设 `Qt::NoFocus`，D 的两个可用导航明确为 `Qt::TabFocus`，均不带 ClickFocus，不经焦点代理导到页面。QSS 重新 polish 后复核。点击外壳本身不能在请求检查前让编辑失焦。程序激活及忙锁应用前先按 E 的编辑契约保护原焦点，不能指望单靠忽略 pressed 阻止失焦。

- 对照 [DevicePage](../../apps/windows/motedeck/src/motedeck/qml/DevicePage.qml) 声明的 `openBluetoothSettingsButton / closeBehaviorSwitch` 和 [ButtonsPage](../../apps/windows/motedeck/src/motedeck/qml/ButtonsPage.qml) 的 `mappingAppsBar / driverManagerButton`。页面根据实际可见性和内部跳转规则提供有效首尾，不把 QML 变量名当作始终可用的控件。各页面对页内代理焦点和跳过规则负责。
- 在 `MainWindow::focusNextPrevChild` 按方向处理边界，优先保留页内输入、弹窗和录入控件对键盘的消费。用 `QPointer` 重新检查控件仍为当前页后代、可见、启用且支持 Tab。失效时在同页焦点链有界查找，最多一圈，候选为空回导航。用 `Qt::TabFocusReason / BacktabFocusReason` 设置键盘焦点。切页后重新查询，不缓存销毁前的首尾。模态层独占时只在层内循环。无全局键盘钩子。

## E. 草稿、临时占用及切页失败 · AC-06、AC-08 至 AC-14

### 本地契约

`src/ui/shell/page_transition.h/.cpp` 的 `PageTransition` 由窗口持有，每窗最多一个切页意图。不解析草稿正文，不调用配置或接收模块。对照 [main.qml 第 108–134、262–289 行](../../apps/windows/motedeck/src/motedeck/qml/main.qml)、[ButtonsPage 第 369–399、2819–2834 行](../../apps/windows/motedeck/src/motedeck/qml/ButtonsPage.qml) 以及[旧控制器停止流程](../../apps/windows/motedeck/src/motedeck/qt_settings_controller.py)。

| 所有者 | 接口及约束 |
| --- | --- |
| 窗口 | `requestPage(rawIndex)` 同步返回 `Ignored / Switched / Pending / PageUnavailable / CleanupFailed`。只有成功提交发 `pageChanged`。`invalidateSession()` 按 C 在换实体、已绑定对象销毁或窗口销毁前使本代所有结果失效。不得将旧页对象或草稿直接用于新实体。T04f 在建立下一视图前先处理原稿，窗口不主动销毁未移交的编辑。 |
| 当前页及已创建的按键页 | `editorState()` 返回 `hasDraft / editorOpen / hiddenForSwitch`，不交正文。`settleInputUiAfterStop()` 只收起已确认结束的临时录入 UI。`hideEditorForPageSwitch()` 停止自动关闭定时器，记住打开状态及目标，隐藏弹层，保留面板展开布局、选择、文本、脏标记和连线。`restoreEditorAfterPageSwitch()` 仅在此前因切页而隐藏时原位恢复一次。方法为 GUI 线程同步、非阻塞、无失败副作用、不得现场重入或销毁页面。没有编辑器的页返回空状态并空操作。 |
| 占用适配 | 每窗可装一次 `InputCleanupPort`（GUI QObject，弱引用）。`state()` 返回 `Idle / InUse / Stopping / Unknown`，持有者尚存、准备或运行中均属占用。`requestStop(ticket)` 启动或附着到同一次清理，只返回 `Rejected / Accepted`。完成用 `cleanupFinished(ticket, Stopped / Failed)`，可同步到达。适配层依据实际资源更新 state，再发布完成。检测与录入都结束后方能给 Stopped。已在停止中只附着，不重复调用实际停止。没有接过适配器且无录入能力的空槽按 Idle 处理。端口存活但状态未确定才是 Unknown，端口销毁按 C 永久失效。两者均不能退回无占用。 |
| 票据 | `CloseTicket`、`CleanupTicket` 为不同类型的不可变共享本地对象，创建新请求时分配，按对象身份比较。窗口另持会话标记，请求带当前会话、源页、目标页和弱焦点引用。旧票据被持有期间身份不复用。队列连接在首次使用前注册值类型，接收者为具生命期的 GUI 对象。不得把地址、票据、代次、焦点对象或草稿写入日志、界面或 IPC。 |
| 观察 | 只交付固定状态 `Ignored / Preparing / Waiting / Committed / Rejected / Failed / TimedOut / Invalidated`。外部失败原因只接受已约定枚举，不接收原生异常、自由文本或文件名。观察者可空，不参与裁决。 |

### 焦点和编辑保护

按键页在自己的编辑控件上处理 FocusAboutToChange、FocusOut，必须在基类清除选区前保留弱控件引用、光标位置、选择锚点与方向，关联当前编辑会话和修改序号。`QLineEdit` 用 `selectionStart()`、已选长度与 `cursorPosition()` 区分正向、反向和无选区。只在原控件、原稿且序号未变时按原锚点、有符号长度恢复，变化后不得覆盖新编辑。此局部状态不进入切页控制器或日志。业务层不能把编辑框的 `editingFinished`、丢焦、隐藏或程序恢复视为保存指令。保留控件真实信号供观察，测试分别计失焦通知和业务提交次数。

- 通过请求初筛后、建目标页或移动焦点前，窗口保存原焦点指针和输入来源，调用 `beginTransition` 让页端记录编辑位置并暂停由切页引起的隐式编辑处理。临时阻挡、失败弹层、忙锁和关闭之前同样先保护。`endTransition` 在提交及焦点稳定、撤销后恢复，或失败层关闭时各配对一次。锁叠加按原因分别解除，永久失效保留原稿冻结状态。不得因解除保护安排补保存。
- 当前页、无效索引、语音和已存在的模态阻挡都不改焦点。等待时原编辑保持焦点与选区。挂载失败或取消且窗口仍活动，恢复原可用焦点和编辑位置。被忙锁、其他模态、最小化或失活打断时不抢焦点，在重新允许时仅对同一编辑且没有新用户焦点选择时恢复。失败层打开期间由其独占焦点，关闭后恢复原可用项，失效则回当前导航。
- 成功后键盘保留触发按钮焦点。鼠标切出编辑页时将焦点移至目标导航，不画键盘焦点线。鼠标返回按键页时，若上次因切出隐藏的编辑器仍可用，先还原面板、聚焦原字段、恢复方向和选区，否则回目标导航。键盘返回不抢导航焦点，页端保留原选区并在用户重新进入该字段时恢复。程序引导按 D 处理。恢复不做文本赋值、不重新打开本已关闭的编辑器。

### 唯一切页动作

1. **初筛。** 在 GUI 线程先要求 0 或 1、目标不同、有效且当前的会话、窗口可见活动、无关闭待定、无忙锁、无模态或其他弹层拦截、无提交中或已有意图。任一不符返回 Ignored，不查询草稿、移焦、建页、停止、撤销既有意图或关弹窗。禁用语音也不穿透。原版 [ShortcutRecorderDialog](../../apps/windows/motedeck/src/motedeck/qml/ShortcutRecorderDialog.qml) 是 modal 且 NoAutoClose。真实层在场时鼠标、键盘、页内及程序请求均在此被拦，不得用切页关闭它。只有无模态拦截的后台占用才走下述停止路径。
2. **准备。** 进入 Preparing，记住源、目标、代次和保护焦点。对已创建按键页读取一次 editorState。允许保留未提交稿切页，与 [002 退出规则](../002-client-architecture/plan.md) 分离。在隐藏槽准备目标。存活工厂本次失败则恢复并返回 PageUnavailable，零停止。先复核会话、锁和模态。占用为 Idle 者带 `Immediate` 许可直接到步骤 4，不建停止票据、不启时限、不要求 Stopped。存活端口 Unknown 走步骤 6，InUse 或 Stopping 走步骤 3。失效按 C 处理。
3. **等待。** 先锁存本代唯一票据、进入 Waiting、连接结果、建立输入限制、设本地单调时钟 5 秒期限，再调用 `requestStop`。使用可替换单调时钟及单次调度器，提前到达只重设余时。此期限仅恢复切页，不取消真实释放责任。允许同步回调，先暂存首次同票据结果，函数返回后重新检查是否仍有效，Rejected 优先于同步成功。Accepted 未完成返回 Pending。确认与计时竞争时以 GUI 消费时刻为准，等于期限已超时。
   - 以透明输入阻挡层覆盖页栈和侧栏，含品牌及导航，不移动焦点。窗口范围的具名事件过滤器阻止新编辑、输入法、滚轮、快捷激活和 Tab 遍历。品牌、页内引导、无障碍、非模态弹层与录入启动命令还要在动作入口检查状态，不能只靠遮罩。已有物理按下的释放事件、取消和占用端的必要清理通知仍交还处理。允许最小化、关闭及外部撤销。禁止整窗禁用、嵌套循环或吞掉系统关闭。
   - 页面浮层提供 `setModalBlocked(bool)` 给窗口，必须在打开前设置，关闭后解除。外壳同时检查 Qt 活动模态窗口和 popup，监听窗口失活及相关 Show 通知。正常的品牌、导航或外壳弹层请求在 Waiting 时被拒绝，不丢当前意图。由外部强制打开的新模态或 popup 先撤销等待，不能让成功结果在其下方切页。
4. **核准后唯一提交。** 两条路径均逐项复核同一会话、源页、目标仍就绪、窗口可见活动、无模态及 popup、无锁变化和关闭待定。Immediate 只允许 Preparing 且仍为 Idle。若刚转为占用则重新走一次步骤 3，转为 Unknown 走步骤 6。等待路径只接受 Waiting、票据匹配、Accepted、消费时未到期、首次 Stopped 且当前 Idle。其他票据直接忽略。失效或锁变化按步骤 5，仍占用、拒绝或超时按步骤 6。进入提交保护，清本次票据、定时器和阻挡。先 settle、再在离开按键时 hide、按 D 提交新页、返回时按需 restore，恢复焦点并解除编辑保护，最后发布一次 pageChanged。旧 QML 在同步分支预隐藏、异步分支靠活动页通知补隐藏。此处统一先隐藏以免过渡帧露出面板。
5. **撤销。** 保存/退出锁进入、只读值改变、外部弹层拦截、窗口失活、最小化、隐藏、关闭请求、换代、失主或销毁都在发生时撤销意图。先作废票据、停止定时器、撤下临时过滤和阻挡，保留活动锁并按焦点规则收尾。实际清理由适配层继续，最小化的停检测复用既有停止。取消关闭、锁解除或重新激活均不补切、不重显提示。迟到成功和失败无副作用。永久失效按 C 独立处理。
6. **有效失败。** 同代、窗口仍可见且活动、无关闭、模态或锁冲突时，端口暂为 Unknown、拒绝停止、Failed、确认后仍未 Idle 或到期都清本次等待、保持源页和真实占用。依照 [main.qml 的 showLifecycleError](../../apps/windows/motedeck/src/motedeck/qml/main.qml) 先调用一次 C 的 `restoreWindow()` 请求激活及刷新，复核仍有效后显示一次错误层。恢复或显示期间用失败处理标记防重入，不把自身错误层当成新外部模态。关闭后可在同一活端口重试。步骤 5 优先，失效、隐藏和销毁后绝不调用 restoreWindow。

### 错误提示

`src/ui/shell/page_switch_error.h/.cpp` 仅实现本次错误。沿用 [SettingsDialog](../../apps/windows/motedeck/src/motedeck/qml/SettingsDialog.qml) 和 [exitFailedDialog](../../apps/windows/motedeck/src/motedeck/qml/main.qml) 的居中窗口内模态层，禁止 `QDialog::exec()`。整窗输入遮罩在外壳之上，背景不能点击穿透，错误层只保留一个。卡宽 408、圆角 14、细边 1、内容宽 360，左右及底 24、上 20、标题行 28、标题下 16、按钮上 20。标题 15 px Medium，正文 13 px 普通色，纯文本换行，按语言测量高度。右上关闭热区 28，向右超出版心 8，图形和悬停对照 [DialogCloseButton](../../apps/windows/motedeck/src/motedeck/qml/DialogCloseButton.qml)。底部靠右一个共享紧凑按钮，最小宽 76、高 30。无新增重试按钮或系统对话框。

- 使用 `MoteDeckShell` 的 `Cannot switch pages` → “无法切换页面”、`Could not stop key recording or detection.` → “无法停止正在进行的按键录入或检测。”、`OK` → “确定”，关闭沿用 B。旧控制器部分异步错误带异常内容，本项只显示原版固定的停止失败文案。在录入规格提供不同的受控原因后才扩展，不泄露内部信息。
- 首次聚焦确定。Enter、焦点空格、关闭或 Escape 均只关本层，遮罩点击不关闭。Tab 和反向 Tab 限本层。恢复原有效焦点，否则回当前可用导航。阻挡期间不得激活其他导航、快捷键或品牌选择。系统关闭仍经 C 的托管入口。显示期间主题变化更新整层外观，原页布局和草稿保持。

## F. 真实桌面对照的独立构建 · AC-14、AC-15

- 在 `tests/CMakeLists.txt` 里定义 `motedeck_shell_desktop`，用 `add_executable(... WIN32 EXCLUDE_FROM_ALL ...)` 和 004 的 `motedeck_configure_target`，输出到 `tests/$<CONFIG>/`。只在 `BUILD_TESTING=ON` 存在，手动显式构建。不注册为 CTest，不替换始终离屏的 `motedeck_ui_tests`。与其共用本配置的 008 译本部署，禁止并发写同一 QM。链接同一 `motedeck_ui`、`motedeck_translations` 和适用的 Qt 入口，禁止再编译产品代码、链接真实业务启动器或调用正式进程工厂。
- `tests/ui/shell_desktop/` 仅提供主函数、启动输入、具名观察和替身。测试主函数在 **WidgetArguments 和 QApplication 之前** 审核 `GetCommandLineW` 经 `CommandLineToArgvW` 的原始宽参数，释放数组。除程序名外严格三个 ASCII 参数，各类别恰好一个，区分大小写且无其他值。只接受 `--appearance=system|light|dark`、`--brand=milo|classic`、`--scenario=plain|draft|deny-once`。未知、缺项、重复或任何额外 Qt 参数立即退出。禁止只检查已由 Qt 消费的 argc。通过后仅把可写程序名与结尾空指针交给 008 参数准备，再复用 DPI 设置和唯一应用对象，检查平台恰为 windows。额外 Win32 解析使用的系统 `shell32` 仅私有链接本测试宿主。
- 宿主直接检查本进程 TEMP、TMP 均为相同的非空绝对现存目录，否则拒绝，不调用会回退其他根的临时路径搜索。用这一明确父目录按 `shell-case-XXXXXX` 模板创建独占的临时子目录，核对其归属后只在该子目录内创建 `MoteDeck/ui.ini`。配置准备及回收在工作线程或 GUI 事件循环之外完成。A 的产品读取器只注入此临时根，不允许搜索真实根。等待工作回收和句柄释放后显式清除此子目录，复查已不存在，绝不清空父目录。
- F 目标复用 A 的 `tests/ui/standalone_widget_session.*`。宿主先核语言符合构建、应加载的译本全部成功，再调用 `ShellStartup::start(Present)`。`WindowSetup::acceptPresentation` 核读取值和有效模式匹配且样式完整。回退、装配失败、平台不符都在首次显示前停止。禁用最后一窗关闭自动退出，按 A 等已受理工作收回和会话释放后才结束。无托盘、真实业务工厂、设备枚举、驱动、全局捕获或 IPC。
- plain 使用两个空槽。draft、deny-once 都在按键页装真实 `QLineEdit` 及测试面板。用户键入固定合成内容并建立非空选区，从字段直接以鼠标按“设备”。宿主在测试字段处理完鼠标选择松开或键盘选择后锁定非空选区和光标基准，FocusOut 或 deselect 不能改写基准，在导航初按、转移开始、FocusOut 前、失败层关闭和返回按键页分别核对焦点、选区锚点和方向。计 `editingFinished` 及业务提交次数。draft 空闲切换。deny-once 第一次离开按键时已有后台检测，停止被拒、确认提示关闭后原字段重新获焦，第二次离开异步确认成功。无模拟真实按键动作或正式保存。只有测试宿主提供这些替身。
- **宿主本地自检。** 仅在内存计事件，不写程序外文件。每次正常验收都需一次实际最小化和恢复，标题关闭或 Alt+F4 二选一。记录最小化到恢复之间恰一次停检测通知、显示恢复后一次刷新（失败提示刷新单独计）、一个托管关闭票据、一次批准、一次最终关闭。最终关闭导致的隐藏另外计。draft、deny-once 再要求一次真实鼠标编辑往返、非空选区和方向相等、原稿未变、真实失焦通知已观察且业务提交为零，拒绝场景另核一次失败及其刷新、两次停止请求和最终一次成功。所有场景记录各实际完成和失效回调，托管关闭应答前排队送一个异源票据，首次确认消费后再投递一次同票据的迟到确认。宿主持窗直到两次队列处理结束，按具名接收槽和同队列的结束通知核无额外关闭、切页或恢复。窗口销毁、读取任务收回、临时根删除均完成后才判成功。此检查不替代 T04c/f 的真实关闭。
- **进程退出码。** 0 表示全部适用自检及清理成功。10 原始参数非法，11 临时根无效或准备失败，12 平台已加载但不是 windows，13 必需译本缺失或加载降级，14 样式、外观读取或装配失败，15 交互次数或选区、迟到结果不符，16 回收失败。先核原始参数、根条件、平台，再做资源和交互检查。已有临时目录的各失败出口仍须清理，清理失败优先 16。缺插件等 Qt 初始化崩溃、无法创建进程、超时或其他退出码只算环境或运行失败，不算拒绝用例通过。
- 旧版对照使用同 DPI 的隔离 Windows 桌面和 v0.4.9 已核实的 Chromecast 基准，按[任务清单 V6](tasks.md)取证。不得仅修改进程环境变量就假定 Qt 应用目录、用户托盘和硬件已隔离。新旧截图只对照适用区域，区分原有可用语音项、本阶段灰显及测试页内容。无法取证时保留可执行步骤和明确的待实测项。

## 共同的构建、隐私及兼容性 · AC-13、AC-14

| 范围 | 接线与验证 |
| --- | --- |
| 构建 | A–E 逐项在 `src/CMakeLists.txt` 的现有 `motedeck_ui` 显式列文件，沿用 AUTOMOC、AUTORCC、Qt 5.13.2、C++17、v143 和既有运行库。A 仅用现有系统 kernel32 处理文件和零时线程检查。V1、F 直接链接 008 翻译库，测试宿主和角色入口不编入 UI 库。F 另私有使用系统 shell32 解析原参数。C 的原生适配仅私有链接系统 `user32`，DWM 经系统目录安全加载并按 RAII 释放，缺少接口可回退。无新增 Qt 模块、Qt 私有头、QML、Python、脚本、QtTest、第三方库、随包字体或额外插件。 |
| 数据与绘制 | 页面选择由入口适配层交付枚举或空值，复用 [14 键标识](../../apps/windows/motedeck-cpp/src/buttons/ordinary_buttons.cpp) 做上游核对。UI 只接受由工厂校验的普通键，独立拒绝 `mic` 与空键，不链接动作执行器、收发或配置后端。图形移植和内嵌两个既有 ICO 增加 Widget 体积。备选 QtSvg、qico、外部文件均增加运行时分发或查找依赖，现有 QtGui 和资源足够。保留素材来源和许可。逐项记录四程序、中文 QM 及依赖差额，F 不增加发行内容。 |
| 翻译 | 新文案先写英文固定上下文，B、E 由实施者显式运行 `motedeck_update_translations`，检查新增词条并在 `translations/motedeck_zh_CN.ts` 补全。沿用 008 的独立提取、校验和生成。普通构建和验证不运行更新目标。中文期待值放入独立 UTF-8 测试资料，禁止从被测 TS 自动生成。 |
| 测试 | A–E 逐项用 `target_sources(motedeck_ui_tests PRIVATE ...)` 加入 `tests/ui/` 下对应 GoogleTest。复用原入口和 `ui.` 发现前缀。沿用 008 的中文部署依赖、英文构建及独立主题夹具，测试前后恢复环境和应用状态。Qt 事件、`QWidget::render`、`QFontMetrics`、具名计数槽和受控时钟足够。F 的桌面宿主不加入常规测试。 |
| 诊断 | 008 资源结果通过原 `ResourceObserver`，不覆盖进程消息处理器。011 只交付读结果、装饰、建窗、关闭及切页固定枚举和适用的数值错误。T04c 接入 [005 白名单](../005-process-logging/plan.md) 前先由提供者和使用方复审事件、角色、退化与导出。现阶段仅用测试记录器验证，不能新增自由字段、借用无关事件或对每次鼠标移动打日志。Debug、Release 均不向日志、标准流、导出、截图元数据或测试报告输出路径、真实设备信息、用户文本、草稿、录音或令牌。 |
| 回归 | 以[清单](tasks.md)的 V0–V6 验证，保留 T04a 正常与回退、004 MOC 和四入口、已合并的 005/009 检查。变动接口需复审直接下游。全量 CTest 中出现独立前置故障应留单独证据和责任项，不得跳过失败或提前标为通过。 |
