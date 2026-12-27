# 008 · 翻译与样式实施方案

对应[范围和验收标准](spec.md)及[清单](tasks.md)。以下路径相对 `apps/windows/motedeck-cpp/`。A、B、C 按顺序叠加在 [004](../004-build-skeleton/plan.md) 上。每次只引用已交付的目标，保留前一步的单独构建和测试。遵循 [002 的职责与审查顺序](../002-client-architecture/plan.md)，共用的 CMake 文件和入口由当次任务串行合入。若其他工作已改变这些文件，先核对差异和受影响的契约，保留已有变更。

## A · 翻译工具及初始词条 · AC-01 至 AC-03、AC-10

### A1. 构建输入

- 在客户端 `CMakeLists.txt` 引入 `cmake/Translations.cmake`。沿用 `cmake/VerifyQt.cmake` 已确认的首个真实前缀 P 和 `motedeck_require_qt_path`。在引入测试依赖之前用 `find_package(Qt5LinguistTools 5.13.2 EXACT CONFIG REQUIRED ...)`，只查 P 下 `lib/cmake/Qt5LinguistTools`，禁用默认搜索与重定根。核对预设或缓存目录、实际配置、版本和 `Qt5::lupdate`、`Qt5::lrelease`、`Qt5::lconvert` 导入位置。包版本取 `Qt5LinguistTools_VERSION`，本机包没有提供组件的 `_VERSION_STRING`。拒绝混用前缀或 PATH 中的同名工具。C 在启用资源编译时同样核对 `Qt5::rcc`。只要求 A 当步实际使用的运行资源。
- 缓存字符串 `MOTEDECK_DEFAULT_LANGUAGE` 只接受区分大小写的 `zh_CN`（未设置时）或 `en`。空值、区域别名和列表均在配置时拒绝。不同语言使用独立构建树，首次成功配置记录树的语言，冲突时要求新目录，避免旧部署混入。B 只给翻译目标传入由该选项确定的私有编译定义。无环境变量、系统区域、配置、命令行或界面覆盖。
- 受版本管理的唯一应用译稿是 `translations/motedeck_zh_CN.ts`。Qt 5.13.2 MSVC x64 本机简体中文原件为 `P/translations/qt_zh_CN.qm`，清单 117340 字节，无 `qtbase_zh_CN.qm`。中文构建只接受 P 中该标准译本。英文运行不需它。此文件有 `QDialogButtonBox / Cancel`，没有 Qt 5.13.2 真实按钮查询的 `QPlatformTheme / Cancel`。A 只验原件，B2 在 Qt 译者中适配，必须用实际按钮验收。

### A2. 源词条和提取

`src/app/resources/text.h` 以 `motedeck::resources::text` 下的具名内联函数按需返回 `QString`。使用 `QCoreApplication::translate` 及下列**字面量**上下文和源文案，不能缓存启动前的字符串、动态拼接待翻译句子、以设备或协议值做上下文。`openApplication(const QString& displayName)` 先翻译再用 `arg` 一次代入。其他函数无参数。A 提供词条，B 建立语言环境，实际页面和托盘在各自任务中调用。

| 上下文 | 函数与英文源文案，按列顺序 | v0.4.9 简体中文 |
| --- | --- | --- |
| `MoteDeckNavigation` | `device` Device、`buttons` Buttons、`voice` Voice | 设备、按键、语音 |
| `MoteDeckDevice` | `selectDevice` Select device、`appearance` Appearance、`interfaceTheme` Interface theme | 选择设备、外观、界面主题 |
| `MoteDeckAppearance` | `followSystem` Follow system、`light` Light、`dark` Dark | 跟随系统、浅色、深色 |
| `MoteDeckTray` | `openApplication` Open %1、`startService` Start service、`startingService` Starting service…、`stopService` Stop service、`stoppingService` Stopping service… | 打开%1、启动服务、服务启动中…、关闭服务、服务停止中… |
| `MoteDeckTray` | `reconnect` Reconnect、`reconnecting` Reconnecting…、`quitCompletely` Quit completely | 重新连接、正在重新连接…、完全退出 |

对照[原菜单](../../apps/windows/motedeck/src/motedeck/qml/main.qml)和[原外观项](../../apps/windows/motedeck/src/motedeck/qml/DevicePage.qml)。打开菜单传入[原产品名](../../apps/windows/motedeck/src/motedeck/product_identity.py) `MoteDeck`，不能用 004 的进程角色名。开关状态判断、菜单显示和可用性归调用方。新增窗口、菜单、托盘、错误、提示、无障碍文本沿用可提取的英文 `tr()`、固定上下文翻译或可译 `.ui`，不能把表中 17 条当成未来完整词表。标识符、代码、注释和测试源码用英文，中文期待值放在独立 UTF-8 测试数据中，不能从待测 TS 生成期待值。

1. `motedeck_update_translations` 是单独显式的维护目标，无 `ALL` 或其他目标对它的依赖。以 `src/` 为生产输入递归调用同前缀 `lupdate`，扩展名至少含 `c,cc,cpp,cxx,h,hh,hpp,hxx,ui`，选项 `-silent -source-language en -target-language zh_CN -locations none -no-obsolete`。不扫描旧版、测试、构建树和第三方。新增生产来源超出该集合时同步扩展。维护者显式运行后复核差异并补译。禁止用会自动更新 TS 的 `qt5_create_translation`。
2. 普通构建用 `qt5_add_translation(... OPTIONS -nounfinished -nocompress)` 从 TS 生成 `motedeck_zh_CN.qm`，仅在构建树使用固定中间目录。同一部署文件只声明一个生成规则，单一目标 `motedeck_qm` 持有该输出。VS 同一树按配置顺序构建。中文部署目标 `motedeck_stage_translations` 依赖它，每次先执行 A3 的只读预检，成功才按 `$<CONFIG>` 创建 `bin/$<CONFIG>/translations/`，用 `cmake -E copy_if_different` 放入应用和 Qt 两个原名文件。测试开启时同时部署到 `tests/$<CONFIG>/translations/`。两程序及相应资源测试分别依赖这一目标。不得以各自的 POST_BUILD 抢写同一目录或只在程序重链接时复制。英文普通构建不部署 QM，显式完整性检查仍生成并核对中文应用 QM。
3. 输入缺失、工具非零退出、输出缺失或复制错误使对应配置或目标失败，保留原译稿，修正后重试。普通目标、测试发现、检查、安装和清理均不得写源码目录。包含空格的路径逐参数传递，使用 `VERBATIM`。失败时不得改成另一语言或从其他机器目录借用旧产物。

#### 两个入口共用的提取判定与译稿保护

Qt 5.13.2 的 `qttools/src/linguist/lupdate/ui.cpp` 在打不开或无法解析 UI 时将错误放入诊断。`lupdate/main.cpp` 的 `processSources` 不检查 `loadUI` 返回值，可能在输出错误后继续 `updateTsFiles` 并返回 0。以下约束同时适用于 `motedeck_check_translations` 的独立提取和 `motedeck_update_translations` 的每次提取。

- 在现有 `cmake/Translations.cmake` 传递相同的工具、选项和输入目录，两个目标都经 `cmake/CheckTranslations.cmake` 的同一具名过程调用 `lupdate`。只为每次调用建立独占的构建树临时目录。分别捕获退出结果、标准输出和标准错误。启用 `-silent` 抑制正常进度。仅当进程正常返回 0、两路均无非空白诊断且输出为本轮可读的非空 TS，才继续解析。显式按字符串长度检查，不能把内容 `0` 或 `OFF` 当作空串，不能依赖本机语言的报错关键词。工具失败或报告诊断时，指出提取步骤和具体输入错误，拒绝部分输出。不能转用旧参考稿或继续发布。
- 完整性检查始终提取到空白路径，按 A3 校验。显式维护也先独立提取这份参考。维护前另存原稿精确字节快照，复制快照为本轮待合并的 TS，第二次只让 `lupdate` 更新该副本。两次都不能将仓库 TS 作为 `-ts` 输出。保留参考、快照、候选三者各自独立，生产输入与提取选项相同。
- 维护目标显式依赖现有 `motedeck_catalog_check`，通过其新增模式 `--publish-update <reference.ts> <snapshot.ts> <candidate.ts> <source.ts>` 完成校验和发布。引用 A3 的全局 XML 和有效键规则，要求候选与新参考双向键集及 `numerus` 一致。维护允许新增的 `unfinished` 和待补译内容，不以发布完整性门槛阻止首次补译。检测到原稿已改变、不可读、候选无效或合并遗漏有效键时返回非零且不写原稿。候选与原稿字节相同直接成功，不更新时间。
- 仅在维护成功路径用 Qt Core 的 `QSaveFile` 在目标同目录写候选，显式关闭直接写入回退。核对完整写入、提交前再次比对原稿和快照，任何失败均放弃临时写入。只有 `commit()` 成功才算原稿替换完成，不允许先删除、截断或直接覆盖原件。提交为最后一个可能影响发布结果的步骤，临时目录清理只处理本轮路径。失败后修正源文件再从新快照重跑。普通构建、部署预检和独立检查无权调用发布模式。此项复用 15 项交审范围内的 CMake 文件和构建工具，不增加运行时组件。

### A3. 独立完整性检查

在 `tools/translations/` 定义构建专用 `motedeck_catalog_check`（`EXCLUDE_FROM_ALL`，仅 Qt Core，输出到 `tools/$<CONFIG>/`）。工具、A2 的维护发布和以下两种检查均独立于 `BUILD_TESTING`。普通中文构建因部署的前置依赖而构建该工具。普通编译不运行 `lupdate`。

1. **部署前预检。** 依次输入 `--preflight`、仓库 TS、部署前应用 QM、P 下 Qt QM。用 `QXmlStreamReader` 核对仓库 TS 为简体中文，禁止 `dependencies`、`dependency`、外部实体和外部文档引用。允许 Qt 默认的纯 `<!DOCTYPE TS>`。两个 QM 以固定路径一次读取完整字节，按 A4 检查自包含结构。拒绝时不复制、不交给 Qt 翻译加载器。Qt 的 `lrelease` 可以把依赖声明保留在二进制中，不能只看编译退出码。
2. **显式完整性检查。** `motedeck_check_translations` 为验收及发布前必过目标，依赖 `motedeck_qm` 和检查工具。用 A2 同一组输入和选项向全新空白路径提取参考 TS，不从仓库 TS 合并。用同一已核对的 `Qt5::lrelease`、同一仓库 TS、`-nounfinished -nocompress` 及 `-qm` 强制生成另一份全新对照 QM。临时目录按配置、调用隔离，不沿用上次结果，不写部署目标及原译稿。调用校验器时依次输入 `--check`、参考 TS、仓库 TS、待验应用 QM、对照 QM，中文另传 P 下 Qt QM。两份应用 QM 均执行 A4、中文标准译本同样核对。强制要求待验与对照的长度和每个字节相同，再执行以下语义核对。校验工具不得自行修复或替换待验文件。所有过程成功才返回 0 并列出有效数量，错误返回非零和来源位置、错误类型。

- 用 `QXmlStreamReader` 按 TS 结构读取，沿用预检限制。键为上下文名、源文案和消歧注释 `comment`，逐键核对 `numerus`。不以行号、译者备注或出现次数区分。源扫描重复引用为同一词条。仓库每个有效键恰好一次且与参考有效键集合相等。参考条目本来未经翻译，只取源信息。发布检查对 `unfinished`、缺少译文、仅空白或重复有效项报错。
- 在 `tools/translations/ts_catalog.cpp` 读取 `translation` 起始标记时先判断 `type`。Qt 5.13.2 的 `shared/ts.cpp` 允许 `variants="yes"` 与 `lengthvariant`，`shared/qm.cpp` 不发布 `obsolete` 和 `vanished`。对这两种停用状态，用已有的逐令牌检查按嵌套深度读到本译文结束，不执行有效正文、复数形式、长度变体或占位符比较，不将该消息计入键集。不能跳过整个文件的 XML 良构、依赖、实体和命名空间限制，不能吞掉后续消息或同一消息的重复 `translation`。有效条目仍只接受单一译文或单个中文复数形式，拒绝有效的长度变体声明和子项。
- A3 的有效源文和译文、A4 的应用 QM、B2 的运行回退共用 `matchingPlaceholders`。Qt 5.13.2 的 `QString::arg` 在 `qstring.cpp` 的 `findArgEscapes` 与 `replaceArgEscapes` 使用 `QChar::digitValue()`。遇到 ASCII `%` 及可选大写 `L` 时，先识别 `n` 或按 `digitValue() != -1` 检出连续数字候选，再检查完整拼写。只允许 `%1` 到 `%99`、`%L1` 到 `%L99`、`%n` 与 `%Ln`。数字必须全为 ASCII、无前导零且至多两位。拒绝全角数字、混合写法、零号和越界编号，不能把它们归为普通百分号、归一化成合法编号或只取前两位。任何一侧含非法候选即不匹配，即使两侧同错或仍保留全部正常参数。
- 按多重集合核对种类、编号和出现次数，允许换序。未形成候选的百分号保留，扫描继续检查后续每个 `%`。例如 `100%` 无参数，`%%1` 含一个普通百分号和一个 `%1`。简体中文复数项恰有一个非空 `numerusform`，普通项不允许混入复数子项。
- 只有通过 A4 的同一份不可变字节才交给 `QTranslator::load(data, size)`。用 `QTranslator::translate` 按完整键核对所有有效译文，复数用 1、2 检查。缺项、空译、内容不一致、QM 不可加载均失败。Qt 允许省略第一条消歧注释，查不到具体注释时可能返回缺省翻译。因此逐条查询仅验证显示值，双向 TS 键集和全新 QM 字节一致性不可省略，兼顾删除项和查到缺省项的情况。检查部署副本与已验文件相同。A 的 `motedeck_resources_tests` 私有链接 `GTest::gtest` 和 `Qt5::Core`，显式加入 `src` 头路径。测试期望语言单独取自配置值。使用 `QCoreApplication`、实物目录和独立词表，不要求 B、C 存在。

### A4. 只接受自包含的 Qt 5.13.2 简体中文格式

`src/app/resources/catalog_guard.h/.cpp` 定义 `CatalogId { QtWidgetsZh, ApplicationZh }`，提供无 I/O 的 `inspectCatalog(CatalogId, const QByteArray&)` 及共用占位符检查，使用 Qt Core 公共类型。A 将这份实现编入检查工具和对应测试，B 将其编入生产翻译库。测试接入 B 后改从库取符号，不能重复定义。结果区分 `Format`、结构合法和结构合法但有 `BadEntry`，合法结果独占原始不可变字节。生产、校验器、测试在任何 `QTranslator::load` 前都检查同一字节快照，不能检查后按路径重开。仅 `lrelease` 生成或转换文件不等于可安全加载。格式依据本机 Qt 源码 `qttools/src/linguist/shared/qm.cpp` 的 `Releaser::writeMessage/save` 与 `qtbase/src/corelib/kernel/qtranslator.cpp` 的 `do_load/getMessage`。后者即使走内存重载，也会打开 `Dependencies` 指定的文件。

- 限定为本版工具默认非压缩、简体中文单复数形式的子集。本机 Qt 原件为 16 字节文件标志、11184 字节索引和 106130 字节消息，共 1398 条，均符合下列布局。数目、大小仅是原件对照，不写成客户端常量。
- 校验 Qt 5.13.2 QM 的 16 字节标志 `3cb86418caef9c95cd211cbf60a1bddd`。只允许依次各一个非空 `Hashes (0x42)`、`Messages (0x69)` 块，必须恰到文件尾。任何位置的 `Dependencies (0x96)`、压缩上下文表、额外复数规则块、未知或重复块、截断、零长块和尾随字节一律拒绝。按块边界解析，不搜索负载中的同值字节。标签长 1，块及变长字段的长度为 4 字节大端无符号整数。任何读取或跳过均先与剩余字节数比较，不用可溢出的加法验证边界。总长须可作为 Qt 的正 `int` 长度。
- 索引每条是两个大端 32 位值，按 Qt 的消息散列值和偏移排序。每个偏移相对于消息块，必须恰好指向一条记录起点，全部起点一一覆盖。逐条核对索引值符合 Qt 5.13.2 `Releaser::msgHash` 对源文与消歧注释的计算。消息区逐条按 `03 译文、08 注释、06 源文、07 上下文、01 结束` 校验。前四项带长度，结束只有标签。译文为合法偶数长大端 UTF-16，后三者为有效 UTF-8，源文和上下文非空，注释允许空。拒绝嵌入 NUL、非法编码、重键、缺标签、记录与索引不符。不得直接将未核实长度交给 Qt 反序列化。
- 结构失败整份标为 `Format`。对合法结构，构建完整性还需 A3。运行时允许应用 QM 缺个别记录，不以全文件摘要限制合法部分译本。单条空白或占位符有误按 B2 隔离，不把坏译文送给控件。结构核对不保证任意文字语义正确，译文仍须与旧文案和独立期待表比对。 Qt 5.13.2 的 `QDataStream` 可将 `<translation/>` 对应的空值 QString 写成 `0xffffffff` 长度。该标记超出 A4 布局，须在读取负载前整份拒绝，不能当作零长度。结构合法的应用记录若译文长度为 0 或只含空白字符，或含非法占位符，则是 `BadEntry`。显式发布检查两类都拒绝，运行时仅后者按条回退。

## B · 语言加载 · AC-04、AC-05、AC-09、AC-10

### B1. 进程与接口

`src/CMakeLists.txt` 增加 `motedeck_translations` 静态库，沿用 `motedeck_configure_library`，公开依赖 `Qt5::Core`，只对本目标启用所需的 `AUTOMOC`。Widget、Service 及其资源测试私有链接。`src/app/resources/` 归入口资源，不合入 005 的 `motedeck_common`，不向 core、buttons、ipc、windows 或 services 反向导入 UI。`text.h` 不依赖会话类型。下表除入口外位于 `motedeck::resources`。

| 契约 | 输入、输出和约束 |
| --- | --- |
| `catalog_source.h` | `CatalogSource::read(CatalogId)` 只接收 `QtWidgetsZh / ApplicationZh`，返回值含 `QByteArray` 和 `Ok / Missing / Access / Io / Format`。生产工厂在应用线程捕获 `QCoreApplication::applicationDirPath()` 下的 `translations/`，两个 ID 固定映射 `qt_zh_CN.qm` 和 `motedeck_zh_CN.qm`。只读精确文件，不接受用户指定目录或搜索路径。测试源可用临时副本。 |
| `catalog_loader.h` | `CatalogLoader::launch` 接收待读 ID 的有序集合及独占的读取源，返回唯一的异步结果。正式实现用具名函数和 `std::async`，测试实现可模拟无法启动、控制完成时机。`TranslatorRegistry::load(CatalogId, QTranslator&, const CheckedCatalog&)`、`install(CatalogId, QTranslator&)` 和 `remove(...)` 只在应用线程调用，正式实现转交 Qt。`CheckedCatalog` 只能由 A4 在结构通过后创建。测试注册器记录每个 ID 的 Qt 装入调用，也能让已通过结构检查和装入的指定译者在安装前或安装后返回失败，并记录移除次序。移除不存在的该实例视为已清理。 |
| `translation_session.h` | `TranslationSession` 是应用线程不可复制的 QObject。构造传入 `Audience::Widget / Service`、独占的 `CatalogSource`、`CatalogLoader` 和 `TranslatorRegistry`、可空的非拥有 `ResourceObserver*`。生产只用固定工厂。语言只取编译值。`start()` 首次接受返回 true，重复、已停或同进程已有活动会话返回 false，无重复读取。`ready()` 为一次无参信号，`outcome()` 按值返回状态、实际语言和两个译本各自的状态。`stop()` 幂等。 |
| `resource_notice.h` | `ResourceObserver::report(ResourceNotice) noexcept` 只接收第 D 节的封闭值。B、C 各自报告本模块的结果。调用方持有观察者直至两者停止。没有日志实例时仍通过 `outcome()` 或样式返回值取得结果。生产入口不能注入测试替身。 |
| `src/app/widget_main.cpp`、`service_main.cpp` | 各自保留 004 的应用对象、角色检查、应用名、业务自检和一次性退出。连接具名启动函数后调用 `start()`。将依赖翻译的初始化及骨架退出调度移到就绪之后。Widget 就绪后构造隐藏 `ui::MainWindow`，Service 保持 `QCoreApplication`，不创建临时托盘。真实菜单由 T04c 在就绪后取词。 |

本轮 B 在 004 隔离副本接线。与 009 A 共用入口的正式合入另按 X 双方复审。B 不依赖 009 的入口目标、头文件或测试。

### B2. 顺序、所有权和恢复

1. 每进程仅一个应用对象。日志已接入时在本角色日志和 Qt 桥之后启动资源会话。`Idle → Reading → Ready → Stopped`，允许提前停止。英文直接安排应用线程异步完成，不创建读任务、不加载译本。中文 Widget 依次请求标准与应用，Service 只请求应用。先按 D 报开始，再用 `std::async(std::launch::async, ...)` 启动一个具名函数。工作线程持有读取源，不访问控件、观察者或会话裸指针。打开精确路径，区分缺失和拒绝访问。读取前后核对完整字节数及文件错误，逐文件执行 A4。每个文件单独捕获读取异常并继续另一文件，交回两份独立结果。
2. 应用线程以会话拥有的短间隔 `QTimer` 具名槽检查 future，仅对已完成的任务取结果，结束即停表。启动任务失败或任务未交回任何结果按 D 处理。英文直达和异常也在 `start()` 返回后才完成。不在应用线程同步等待读盘或手动循环处理事件。按 D 固化结果并通知，发出 `ready()` 后不得再访问可能已销毁的消费者。
3. 只将通过 A4 的原字节交给应用线程的 `QTranslator::load(const uchar*, int)`，检查返回值和非空译本，失败为 `Format`，绝不用路径重开、区域目录搜索或截短回退。字节有效到对应译者销毁后。Widget 先装标准，再装应用。Service 只装应用。经 `TranslatorRegistry` 检查每次安装结果。Qt 可能在返回 false 前已把指针加入列表，安装返回失败时也须立即按实例移除，不得弄丢所有权或删除其他译者。
4. **实际标准按钮。** Qt 5.13.2 的 `qdialogbuttonbox.cpp` 创建与重译均调用平台 `standardButtonText`，`qplatformtheme.cpp` 用 `QPlatformTheme` 查 `Cancel`。标准译者先用基类查询原请求，仅在未命中、上下文为 `QPlatformTheme`、英文恰为 `Cancel`、无消歧且 `n == -1` 时查本译本的 `QDialogButtonBox / Cancel`。对标准译本只采用非空、占位符匹配的结果，其他结果按未命中处理。通过基类取值，不能递归调用应用翻译，不能硬编码中文或向应用 TS 填入 Qt 词条。应用译者对这两个保留的 Qt 上下文始终返回空值 `QString()`。标准译本缺失或撤销后该按钮回到 Cancel。扩展到其他标准控件前按实际上下文和实物验证加入白名单，不能广泛改写上下文。
5. **逐条回退。** 对应用译文先按 B3 核对完整逻辑键，只取对应物理记录的原始翻译，按 A3 的同一占位符规则与源文比较，在 `arg` 或复数替换前拒绝空白及参数错配。未命中或拒绝时返回空值 `QString()`，由 Qt 返回英文源文，再由调用方正常代入。表内 `Open %1` 即使译成含 `%2` 或保留 `%1` 又追加 `%０` 的错误句子也须显示 `Open MoteDeck`。合法部分译本保留其他词条。运行守卫对结构合法但已知存在错译的应用记录标记 `BadEntry`，该译本可用且记录降级。运行时不以未知词条推断文件损坏。标准译者只处理 Qt 字符串，不接管应用上下文。本轮应用上下文均用 `MoteDeck` 前缀，标准译者对该前缀一律返回空值，避免吞掉源文回退。
6. **提交和终止。** 应用译本失败时移除本次已安装的标准译者，实际语言为英文。仅标准失败时保留应用中文。结果为 `Chinese / ChineseWithoutQt / EnglishBuild / EnglishFallback`。每个文件另有 `NotRequested / Pending / Installed / InstalledWithGaps / Failed / Withdrawn / Cancelled` 和适用的 D 原因。Service 正常中文为 `Chinese`。工作完成后先核对本会话未停止，再在应用线程完成装入和安装。若安装引发同步事件重入停止，只置取消位，当前安装返回即中止并撤销。任何无消费者的迟到结果均不再安装。
7. 退出先停新请求并销毁使用文本的窗口、托盘及回调。应用线程停定时器、阻止迟到就绪，逆序移除本会话装入的译者，再释放对象和字节。提前取消时，004 骨架在主事件循环结束后、应用对象释放前收回未结束的读任务。接入 009 时，按 X 从启动时起即由入口管理线程持有并收回真实读取任务，再确认资源清理、解除 Qt 桥和关闭日志。严禁丢弃最后一个尚在运行的 async future 导致交互槽隐式等待。会话在所有读取收回后才释放单实例占用。应用最后释放。
8. T04c 将顺序扩展为 Widget 翻译就绪、连接或请求后台、取得已存外观、应用样式、显示首屏。后台不可用时仍用本地资源展示恢复状态。Service 翻译就绪、检查配置与清理状态、再创建原生托盘。Widget 退出不影响 Service 译者。Receiver、Watchdog 只传稳定状态和结构化参数。

### B3. 应用消歧键与 A4 的交界

`QTranslatorPrivate::do_translate`（Qt 5.13.2 的 `qtranslator.cpp`）在指定消歧注释未命中时自动以空注释重试。`shared/qm.cpp` 的 `containsStripped`、`saveQM` 和 `Releaser::insert` 还有相反的影响。某组上下文和源文若无空注释消息，编译时可将第一条非空注释写成空注释，后续同组注释才保留。空注释历史项也可能阻止这种省略。只比对返回值、只检查 QM 是否有同名注释、按 TS 字典序猜第一条都会误判。因此用生产 TS 保留逻辑键信息，在 A4 核准的不可变快照中确认物理记录，二者分开处理。

**只读的构建输入。** A01–A04 的 `readTs`、`CheckedCatalog`、`inspectCatalog`、检查目标、原 TS、两个 QM 名称及部署规则不变。B 在自己的 `src/CMakeLists.txt` 定义仅构建期 Qt Core 工具 `motedeck_catalog_keys`。入口放 `tools/translations/catalog_keys.cpp`，直接将已验的 `ts_catalog.cpp` 编入本工具，复用 A 的读接口，不修改 A 目标。沿用 `motedeck_configure_target`、`EXCLUDE_FROM_ALL` 和 `tools/$<CONFIG>/`，不链接进客户端。中文构建用该工具读取 `motedeck_ts`，不调用 `lupdate`，也不读取或生成其他 QM。

- 按上下文与源文分组。仅为含有效非空 `comment` 的组输出该组逻辑键，含同组真实的空注释键。每项保存三段精确 UTF-8 字节及唯一中文译文的 UTF-8 字节 SHA-256（Qt Core `QCryptographicHash`，不裁空白、不归一化）。用来区分省略注释后可能归属的多个键，不作为整份 QM 的校验或译文来源。跳过已停用消息，未完成或无译文的键不提供译文摘要，不得据此承认缺译。A 的正式发布检查仍须通过。当前 17 条均无消歧，生成空表，不硬编码条数或人工登记新词。
- 工具输出固定排序、按字节转义的私有生成头。配置独立的构建树路径，唯一生成规则显式依赖目标、工具文件与 TS，`VERBATIM`，沿用 P 的运行环境。用临时输出成功后按内容更新，失败使本次构建失败，不采用旧表。明确 `motedeck_translations` 编译前依赖，支持仅建任一程序及关闭测试。相同表不改时间，普通无消歧词改译仍仅更新部署 QM。消歧组的键或摘要有变才相应重编和重链。英文产品目标使用空表，不引入生成或读盘依赖。测试合成表须另用目标和路径，不能覆盖生产表。无源码回写、运行时 TS、旁路索引文件或额外译本。记录工具大小与运行程序实际增量，工具不入包。

**只在 B 解释逻辑键。** 在 `src/app/resources/` 内以独立内部类型 `ApplicationKeyIndex` 完成。真实读取线程在 A4 成功后只读 `CheckedCatalog::bytes()` 的应用部分，按已验块、记录和各字段长度逐条取上下文、源文、注释和译文。仍检查剩余长度，保留显式长度，不把原始字节强转为未对齐指针。不得另开文件、再接受未经 A4 的输入或用 Qt 私有接口。结构不一致作为 `Format` 终止该文件。每项只保留必要的自有字节或受快照生存期保护的偏移。不得因一条缺失或坏译文拒绝整份合法部分译本。

1. 逻辑键和物理键均为上下文、英文源文和消歧注释三元组。空指针注释与空串同义，其他字节逐一比较，`n` 只用于复数替换。每组先登记全部有显式非空注释的物理记录，仅能命中自身。空白或参数错误的记录也占用自身键，显示值仍按 B2 拒绝，不能改借其他键。记录顺序不影响归属。
2. 没有消歧元数据的组，物理空注释只能供空注释查询。对于有元数据的组，先从全部逻辑键中扣除有显式物理记录的键。若有一条物理空注释记录，只能在剩余键中找与该条译文摘要一致的唯一候选。完整译本中即使多个译文相同，显式键已扣除，唯一余项仍能恢复。缺一条后重编使另一条注释被省略时也按相同办法恢复。绝不能以同一物理记录服务多个逻辑键。
3. 找不到记录时按正常未命中处理。若省略后的记录无可信候选或多个候选拥有相同译文且无可区分信息，只隔离这条，标为 `BadEntry`，不推断它属于哪项。例外的原因是两份不同缺键的 TS 可以编成逐字节相同的部分 QM。完整组与其他能精确识别的同组记录不受影响。保留配套 TS 中未发布的空注释占位可让测试编出显式注释对照物，不能为此改写生产 TS。
4. 索引按值随 `CatalogLoadResult` 交回，Qt 标准译本不需要此索引。应用成功结果缺失索引即 `Format`，不回退到基类宽松查找。安装前将应用索引交给 `GuardedTranslator` 独占，和快照一起保持到卸载结束。应用查询先用完整逻辑键查索引，无对应记录立即返回空 `QString()`。命中只将已确认的物理键传给基类取原值，再按 B2 检查，不能将原逻辑注释直接交给基类重试缺省项。拒绝或缺失仍由调用方代入英文参数。标准按钮只走 B2 白名单。读取线程不操作 Qt 应用对象。测试加载器交回的应用成功结果也须包含按相同规则建立的索引。B 不改变 `CatalogLoader::launch` 的所有权和异步契约。

### B4. 本地与 UNC 安装目录

`catalog_source.cpp` 在应用线程保留 `applicationDirPath()` 返回的完整目录，拒绝空目录。读取线程将固定 `translations` 和两个允许的文件名拼接成完整 Windows 绝对路径后，按 Qt 5.13.2 的 `qfsfileengine_win.cpp` 长路径处理原则交给 `CreateFileW`。复用 Qt Core 字符串和 Win32，不调用 Qt 私有 API，不依赖进程清单、注册表、盘符映射、短文件名或工作目录。

- 内部纯函数只处理已捕获目录和受限 ID。将分隔符转为反斜杠，保留卷根和共享根。普通盘符绝对路径变为 `\\?\C:\...\translations\...`，普通 `\\server\share\...` 变为 `\\?\UNC\server\share\...\translations\...`。已有两类扩展前缀的路径只保留一个前缀。检查扩展前缀应早于普通 UNC。不可把设备命名空间、缺共享名、相对路径、盘符相对路径或嵌入 NUL 当作合法目录。不能通过当前目录补全，不能截断 UTF-16 或使用 `MAX_PATH` 定长缓冲区。无效目录返回 `Io`。
- 对同一文件仅按转换后的路径打开一次，不在失败时搜索其他位置。保留原有只读共享、磁盘文件校验、大小和读完后复核、RAII 与错误分类。立即保存打开失败的 `GetLastError()`。找不到文件或目录为 `Missing`，拒绝访问及共享冲突为 `Access`，其他打开或读取错误为 `Io`，内容结构仍归 A4。诊断不含路径。测试可直接覆盖内部转换函数，真实读取则由部署在临时长目录的测试进程调用无参生产工厂完成，不开放生产目录参数。

## X · 与 009 A 共用入口 · AC-11

008 和 009 X01–X04 是同一个独立接线单元。主仓顺序为 007、008 A、009 A。先取得双方同版 X01 通过记录、008 B04 和 009 A 的 T05 独立通过记录，再以含已验 009 A 的独立集成树接入 B 库、测试和目标增量。保留 009 的四个正式程序、隔离程序、`motedeck_entry_widget`、`motedeck_entry_service` 对象目标和 `EntryHost`。每个角色入口只编译一次，正式和隔离程序复用。沿用 A 的部署规则，核对对应程序旁的译本。逐项适配共享文件，不能复制 B 的两个 004 入口、重复定义目标或恢复直接退出定时器。B04 的独立副本证据不能替代 X04。X 不修改 A/B 已验行为、005 事件目录或辅助角色。

1. **入口初始化。** 沿用 009 的单个 `QtMessageGuard` 和管理线程内单个 `QtLogBridge`。桥初始化确认后，应用线程为 Widget 或 Service 创建唯一的 `TranslationSession`，先连接再启动。会话的 `ready` 只表示语言已选定。应用线程把同一轮的资源就绪和管理线程的回收结果分别保存。若已受理，必须同时收到 `ready` 和本轮成功回收交付确认，两者先后均可。英文或提交前未受理只等 `ready`。每次推进先核对本轮、无停止、无交付失败、尚未初始化，再创建隐藏窗口或执行 Service 自检，成功后按 009 标记本地就绪并安排后续动作。与停止交界时再次检查，不允许重复初始化或补发就绪。C 的样式以后在 Widget 建窗前应用。资源事件实际日志接线仍留 I01。
2. **单次移交。** 009 的 `src/app/process/` 使用已有 `CatalogLoader` 接口。应用线程取得 `std::promise<CatalogLoadResults>` 的唯一 future，在单槽中一次移交请求、独占源、真实 `makeCatalogLoader()` 和 promise，并明确记录是否已受理。受理后槽不可丢弃、覆盖或退回未受理，管理线程不依赖会话存活或主循环仍运行才能完成。未受理不启动任务，抛出或返回无效 future，B 归为 `WorkerStart`，不发布回收通知。英文不申请槽。应用线程只持代理 future，不持有真实 async future，不同步等待读取或回收。
3. **真实回收与代理交付。** 管理线程取走受理槽后调用真实 `launch` 一次。抛出、无效或 deferred 时为每个请求项合成 `WorkerStart`。有效 async future 只由该线程持有并 `get()` 一次。成功时原样移动整个 `CatalogLoadResults`，包括两项状态、快照、`applicationKeys` 和错误。真实 `get` 抛出时合成各请求项的 `ReadException`，仍以普通结果兑现 promise。上述情况只要兑现成功即发布本轮唯一的成功回收确认，允许 B 按 D 降级，不能单因取值抛出将入口标为清理失败。启动、取值和交付均不持有应用线程停止所需的锁。
4. **代理交付失败。** 把管理线程交付状态与 `ResourceError` 分开。若无法兑现本轮 promise，先在独立于会话的本轮状态中锁存交付失败，禁止初始化，随后释放未兑现的 promise 使代理 future 可终结（`broken_promise`）。真实任务已经收回且代理 future 已经可终结，才发布本轮唯一一条带失败的回收通知。成功和失败使用同一条不依赖会话或 `ready` 的确认路径。应用线程无论先收到哪个事件都不能用资源结果代替交付确认，失败一经确认即按停止路径清理。已经早停仍要收取这条失败通知并保留失败。不能建立隐藏窗口、执行角色自检、宣告本地就绪或启动业务，按 009 清理失败返回非零。
5. **停止与销毁。** 应用线程一旦锁存停止，立即封闭初始化和新请求。对尚未就绪的会话就在本次停止处理中调用 `stop()`，不能等待管理线程取到槽、真实读取结束或回收通知才取消。已有消费者时先销毁消费者再停会话。安装期间同步重入时按 B2 置停，必须等当前安装、撤销和通知调用栈退出后再析构。忽略过期就绪，仍接收本轮回收结果，不因早停丢弃受理槽。
6. **两条收尾路径。** 主 `exec()` 仍运行时，直接在该事件循环处理回收。主循环被提前结束则按 009 第 5 节锁存停止，并用收尾事件循环处理同一确认。两条路径共用状态，回收先到或跨循环到达都只消费一次。必须先结束会话停止和所有相关回调。此时若无待收槽，或本轮已确认真实任务收回且代理可终结，才在应用线程析构会话并回报资源清理完成。管理线程之后才拆桥、关日志并退出。不得先等管理线程退出或强制等主循环返回才销毁会话。管理线程等应用清理前须已完成槽处理并送出确认。应用对象最后释放。

### X 的程序终态和隔离依赖

按 009 的 `EntryResult::exitCode()` 计算。VX 固定外部 `quit` 码为 0，其他服务与清理正常。已受理与否取决于单槽发布，启动终态按应用线程首先锁存的停止或交付失败决定。管理线程已经锁存失败而通知尚未送达时，应用线程如果先停止，仍按先停处理。成功交付后的普通读取故障只影响 B 的语言选择。

| 情形 | 启动 / 清理 / 返回值 | 资源层和入口动作 |
| --- | --- | --- |
| 正常启动，含英文、提交前未受理、启动失败或真实取值异常后正常交付 | `Succeeded / Succeeded / 0` | 按 D 完成一次资源就绪，满足第 1 项后进行角色初始化与本地就绪。 |
| 初始化前先停，未发生交付失败 | `NotApplicable / Succeeded / 0` | 未提交资源终态立即取消。终态已提交不重复上报。停止后禁止再初始化。 |
| 先收到交付失败，未先停 | `Failed / Failed / EXIT_FAILURE` | 即使先观察到资源层 `ReadException` 与 `ready`，也禁止启动。 |
| 已提前停止后收到交付失败 | `NotApplicable / Failed / EXIT_FAILURE` | 不改已锁存的启动结果和已取消的资源终态，必须记录清理失败。 |

交付失败按 009 既有 `process.cleanup` 的 `failed / stage=cleanup / reason=unavailable` 和 `process.exit` 的 `failed` 验证，MSVC 的 `EXIT_FAILURE` 为 1。无新资源错误码或自由字段。

仅在 Widget、Service 共用入口通过链接工厂 `makeTranslationDependencies(Audience)` 提供依赖。正式工厂选择 B 的生产源、加载器、注册器和正常交付。隔离工厂才可包装或替换它们、挂接内存观察者、控制提交前失败、通知顺序、同步安装重入，并在真实 `get` 完成后、`set_value` 前使交付抛出。测试通过相同适配器、受理槽和回收路径，不改 B 的会话或正式程序接口。在隔离工厂用具名转送器区分真实 `TranslationSession::ready` 的产生和 `EntryHost` 对它的消费。可以暂存送给宿主的就绪通知，或让管理线程在释放 promise 后有界延后发布回收通知。不可阻塞 Qt 线程、操纵会话私有定时器或伪造回收。停止时撤销转送，迟到的转送不再触发初始化。

中文真实部署保留 17 个应用词和两个 QM，英文不需译本。消歧正例只由隔离工厂替换 `CatalogLoader` 提供，复用 V2-R K 的 `motedeck_fixture_catalog_keys`、`motedeck_catalog_fixtures` 和独立 UTF-8 期待表。隔离测试按配置引用 `key-fixtures/` 内的已生成数据，不能覆盖生产表、修改部署或把测试源链接到正式程序。隔离加载器在工作线程对指定应用 QM 调 `inspectCatalog`，用该 `CheckedCatalog` 和始终来自 `full.ts` 的 `fixture_catalog_keys.h`，调用 `ApplicationKeyIndex::build(*catalog, applicationLogicalKeys.data(), applicationLogicalKeys.size())`。按 B3 传回快照、索引和错误，含歧义时的 `BadEntry`。经真实注册器和会话取值。


## C · 通用主题与控件 · AC-06 至 AC-10

### C1. 资源和应用接口

Qt 5.13.2 的 `qapplication.cpp` 在控制器运行前可能载入外部样式。由 `src/ui/widget_arguments.h/.cpp` 的具名 `WidgetArguments` 在 **构造 QApplication 前**处理参数，Widget 正式入口和 T02c 共用入口对象只走这一处。保留有效的 `argv[0]`，按 Qt 的 ASCII 规则完整剔除 `-stylesheet`、`--stylesheet` 及它们后面的一个值，缺值也剔除。等号形式 `-stylesheet=...`、`--stylesheet=...` 整个参数剔除。逐项处理重复项，无需解析、打开或记录路径。其余参数原序原值保留，独立存储可写的 argc、字符串和以空指针结束的指针数组，存活至应用对象销毁之后。不把原始参数重新交给 Qt，不在读取之后才清空样式。此处理只用于 Widget，不能引入生产测试开关。

- `resources/motedeck_styles.qrc` 列入 `motedeck_ui`，仅该静态库开启 `AUTORCC`。资源别名固定为 `:/styles/common.qss`、`:/styles/light.qss` 和 `:/styles/dark.qss`，对应 `resources/styles/` 同名 UTF-8 文件。通过全局命名空间具名函数一次调用 `Q_INIT_RESOURCE(motedeck_styles)`，首次读取前显式引用，保证 Release 优化和静态库链接下不被剔除。资源在 Widget 进程有效期内注册，不随切页、窗口销毁或主题切换注销。
- `src/ui/theme_controller.h` 下的 `motedeck::ui::ThemeController` 在 GUI 线程独占应用级样式，构造传入 `QApplication&`、独占 `StyleSource` 和可空的 B 观察者。`StyleSource::read(StyleId)` 只接受 `Common / Light / Dark`，返回资源字节与状态。默认实现只读上述内嵌资源，测试可提供受控副本。通知头只用标准值类型，UI 无需链接诊断库或拥有 B 译者。控制器生命期覆盖窗口及弹窗，停止时断开调色板和焦点监听、清理自身状态，在 QApplication 销毁前释放。
- `applyMode(std::optional<int>)` 返回 `ThemeResult`，含请求的规范模式、当前有效主题 `QtDefault / Light / Dark`、本次结果 `Applied / Unchanged / KeptPrevious / KeptDefault`、失败的资源及原因（如有）。`current()` 返回最后结果。`systemWindowChanged(QColor)` 只更新活动窗口色并在跟随时重新求值。对调用方区分请求值和实际已应用值，不能把保留旧外观报告为切换成功。
- Widget 在 B 就绪后、隐藏窗构造前使用缺省模式。T04b 以已保存的模式替换缺省输入，T04d 将 [原外观选择](../../apps/windows/motedeck/src/motedeck/qml/DevicePage.qml) 的 0、1、2 交给同一接口。旧入口把应用名设为 `MoteDeck`，004 中为 `Widget`。后续读写须显式按旧产品 `AppConfigLocation/ui.ini` 与 `appearance/themeMode` 定位，不能按角色名推导新目录、重命名旧文件或把模式塞入业务 JSON。测试不得读取真实外观文件。

### C2. 模式和回退

1. 首次设样式前读取应用调色板 `QPalette::Active, QPalette::Window`，随后通过 `QGuiApplication::paletteChanged` 的具名槽更新最近的系统色。原版亮度小于 0.5 判深，等于阈值取浅。将判定提成纯函数 `isDarkWindow(double r, double g, double b)`，输入归一化分量，等价比较 `299 × r + 587 × g + 114 × b < 500`，便于直接测等号边界。模式 0 跟随，1 固定浅，2 固定深。未设和非法模式规范为 0。无有效色时沿用最近有效色，首次无色取浅。显式模式也记住外部色变化，恢复跟随时按最新值计算。忽略本次设样式引起的自身调色板通知，禁止从已染色的控件反推系统色。
2. 不调用 `QApplication::setPalette` 或 `QGuiApplication::setPalette` 覆盖全局调色板，不手动改 `Qt::AA_SetPalette`。Qt 5.13.2 的 `qapplication.cpp`、`qguiapplication.cpp` 会在显式设置应用调色板后阻止后续平台主题刷新。仅在主题控制器中对 `QLineEdit` 实例统一设 `QPalette::PlaceholderText`，保留其他角色。首次应用、换主题完成后更新已有实例，新建控件在首次显示及样式重新生效后同步。使用应用事件过滤器和具名方法，延后处理时绑定控件生命期，比较当前提示色并防止重入。Qt 5 Windows 的 `qwindowstheme.cpp` 以 `COLOR_BTNFACE` 生成 `Window`。只承诺按实际活动窗口色跟随，不假设系统明暗开关必然改变该色。实机记录须区分两者。
3. 切换时先完整准备公共表和目标主题。仅允许自带 QSS。构建时对三个源文件分别计算 SHA-256，生成私有构建树头文件，显式登记该三文件的 `CMAKE_CONFIGURE_DEPENDS`。运行时按对应 ID 核对原始字节、摘要、严格 UTF-8 和非空内容，再转为字符串。双表均有效时以单个换行拼接，共用入口调用一次 `QApplication::setStyleSheet()`。Qt 此接口无成功返回值，摘要只检测运行资源变化，源样式语法与实际效果还须按清单以告警检查和控件渲染核验。
4. 初装失败时不修改默认样式、字体或调色板。已有成功样式时保持上一组完整样式与字体，记录失败并保留新的模式请求，允许随后用同一输入重试，无后台重试循环。仅上次成功且目标主题未变时可以跳过重复应用，仍更新跟随策略。失败后首次成功恢复另报告。变更不新建控件、不清字段、不重置选项、禁用或焦点。禁用态由调用方明确设置 `setEnabled(false)` 和焦点策略，样式只呈现状态。

### C3. 共享样式契约与旧版状态

`common.qss` 管控类型、子控件、用途、尺寸、间距和字形大小。两份主题表使用同一组选择器，分别给出颜色和状态。业务控件只给稳定用途和实际状态。就绪后改变用途或键盘焦点属性，由主题模块统一重新 polish 对象并刷新，禁止按译文、页面对象路径或内联 QSS 选色。布局交给布局管理器。以下数字为逻辑像素，颜色每对均先浅后深。

| [Tokens.qml](../../apps/windows/motedeck/src/motedeck/qml/Tokens.qml) 部位 | 浅色 / 深色 |
| --- | --- |
| 背景、面板与侧栏、内嵌区与输入底色 | `#f5f5f5 / #0f0f0f`，`#ffffff / #181818`，`#f0f0f0 / #212121` |
| 正文与强调、次文、弱文和禁用、强调反色 | `#141414 / #f2f2f2`，`#525252 / #b3b3b3`，`#6b6b6b / #949494`，`#ffffff / #111111` |
| 分隔、强边、悬停、浅选中底 | `#e6e6e6 / 白 7%`，`#d4d4d4 / 白 14%`，`黑 5% / 白 6%`，`#f0f0f0 / #242424`。透明度取最接近的 8 位 alpha。 |
| 成功、错误 | `#16a34a / #4ade80`，`#c42b1c / #ff6764`，仅实际状态使用。普通控件和选中态保持黑白灰。 |

字体沿用[原入口的字体替补](../../apps/windows/motedeck/src/motedeck/qt_settings_app.py)和[字体测试](../../apps/windows/motedeck/tests/test_system_font_packaging.py)。用 `QFontDatabase` 判断 Segoe UI Variable Text 存在才优先选择，否则用 Segoe UI。标题优先 Variable Display，其次正文字体。汉字依次用 Microsoft YaHei UI、Microsoft YaHei，缺失时交给系统替补。控制器一次建立应用字体和替补，重复切换不追加，不分发字体文件。QSS 中文字大小为 px，正文和收起的下拉框 13、文本输入和弹出选项 12、导航 11。普通控件高 30、圆角 8、细线 1，聚焦不改变布局。处理盒模型使**外框**尺寸达标，勿把内容高度直接设为外框高度又另加边距。

| 对照与选择器 | 必须核对的状态 |
| --- | --- |
| [CompactButton](../../apps/windows/motedeck/src/motedeck/qml/CompactButton.qml) · `QPushButton` 的 `mdRole` | 无属性按描边，`flat / outlined / primary` 左右留白分别 8、12、14。主按钮强调底反色字，悬停 `#2b2b2b / #dcdcdc`，按下 `#000000 / #c9c9c9`。描边按钮悬停和按下用内嵌底。`inverse` 用于深色主卡的“选择设备”，底色正常、悬停、按下为 `#f2f2f2 / #ffffff / #e8e8e8`，字 `#141414`。禁用字为弱文，底色透明度浅 40%、深 55%。字重和焦点环见 C3.2。 |
| [CompactTextField](../../apps/windows/motedeck/src/motedeck/qml/CompactTextField.qml) · `QLineEdit` | 左右留白 7，输入底，获得焦点边线转强调色，选择为强调底反色字，禁用和提示为弱文。Qt 5.13 的提示文字颜色由统一的 `QPalette::PlaceholderText` 配合主题设置，不在业务控件重复设置。 |
| [SelectionComboBox](../../apps/windows/motedeck/src/motedeck/qml/SelectionComboBox.qml) · `QComboBox`、`QAbstractItemView` 及其 item | 非编辑下拉框左 10、右 34，保留箭头区域，面板底和强边，悬停转内嵌底，键盘聚焦强调边，禁用弱文。弹出选项行高 28，浏览行用浅选中底，文字清晰。列表选中、禁用和悬停分别核对。交互、弹出定位和与实际编辑器的边界见 C3.1。 |
| [CompactSwitch](../../apps/windows/motedeck/src/motedeck/qml/CompactSwitch.qml)及设备页滚动区 · `QCheckBox`、`QScrollBar` | 普通复选框沿用系统勾选符，公共表统一文字、间距和焦点，主题控制勾选、悬停与禁用可辨。滚动条两方向复用轨道、滑块及悬停、按下和禁用色，尺度沿用平台度量，滑块与轨道须有区分。原页面使用的 38 × 22 开关、16 圆形滑块及实际滚动方向策略由 T04d 复现，不能拿普通复选框替换原开关。 |
| [NavButton](../../apps/windows/motedeck/src/motedeck/qml/NavButton.qml)与[ChipGroup](../../apps/windows/motedeck/src/motedeck/qml/ChipGroup.qml) · `QPushButton` 的 `mdRole=nav / chip` | 导航样例 72 × 56，`mdCurrent=true` 采用强调色，其余为弱文，禁用不显示按下、悬停或选中反馈。实际导航不依赖按钮自我切换。外观选项高 26、左右 12，选中为面板底、细边和正文。只验证文本样例，图标、容器、动画和业务动作归后续页面。 |

禁用规则优先，其他伪状态要求 `:enabled`，按下优先于悬停。选中必须在失焦后仍可辨。按钮和组合框的键盘焦点由主题模块事件过滤器在 Tab、反向 Tab、快捷键等焦点进入时设置 `mdKeyboardFocus`，鼠标按下或失焦清除。输入框直接使用 `:focus`。焦点反馈沿用原版强调线，保持外框和文本位置，禁用样例点击、Tab、空格和对应快捷键均不触发。过滤器只更新样式状态，不截获业务输入。对照[旧窗口测试](../../apps/windows/motedeck/tests/test_qt_settings_app.py)的 `test_navigation_switches_on_press_without_internal_check_state`、`test_regular_frames_share_one_hairline_width` 和 `test_windows_prefers_the_segoe_variable_ui_font`。

#### C3.1  普通下拉与选项视图

[旧入口](../../apps/windows/motedeck/src/motedeck/qt_settings_app.py)选用 [PySide6-Essentials 6.11.1](../../apps/windows/motedeck/requirements.txt) 的 FluentWinUI3。核对其 `ComboBox.qml` 的 `popup` 和 `Config.qml` 两种底色下的展开配置，结合旧 `SelectionComboBox.qml`、[复合动作选择](../../apps/windows/motedeck/src/motedeck/qml/CompositeActionDialog.qml)和[原测试](../../apps/windows/motedeck/tests/test_qt_settings_app.py)的 `_select_combo_option`。以下为普通非编辑列表稳定展开后的对照值。旧依赖只作源码参照，不打包它的 QML、插件、位图或字体。

1. **共用接口。** 在 `src/ui/` 给 `motedeck_ui` 增加 `motedeck::ui::SelectionComboBox`，继承 `QComboBox`，保留标准模型、`currentIndex`、`highlighted`、`activated` 和 `currentIndexChanged`。由控件统一建立 `QListView` 和归该视图持有的 `QStyledItemDelegate` 子类，使用 `setView`、`setItemDelegate`。主夹具、弹窗与后续同用途控件复用这一实现。公共尺寸、边距、用途和状态继续走 C1 的三份表。专用子控件规则限定该类型或稳定用途属性，不能使普通 Qt 控件丢失原有箭头。由首次有效主题激活专用绘制、委托和几何适配。首次资源失败时原样采用基类绘制、委托及弹出路径，成功恢复时在下次展开前启用适配，不重建控件、不替换业务模型或重置索引。
2. **普通列表。** 将 `combobox-popup` 设为 0，开启下拉列表鼠标跟踪。Qt 5.13.2 的 `qcombobox.cpp` 在 `SH_ComboBox_Popup` 为真时走菜单委托，关闭正常竖向滚动条、忽略 `maxVisibleItems` 并将当前行对齐控件。不得依靠这种模式取得行高。用普通单选、不可编辑、零行间距的列表，竖向按需滚动，禁横向滚动。行委托显式给出 28 高度，普通行左右各 7 的文字区，12 像素单行纯文本、垂直居中，不能再叠加菜单图标槽、助记符或框架的额外文字缩进。背景、边线、禁用色和选中色由公共样式及主题调色板提供。委托可用样式选项绘制无字的行底，再在精确文字区绘制内容。当前已提交项用 `QFont::DemiBold`，其他为 `Normal`。浏览只将浅选中底移到高亮行，不得让旧选中、悬停与键盘浏览留下多个高亮。禁用行用弱文，不得提交。
3. **收起态与箭头。** 文字为 13 像素 `Normal`。从外框算，文字区左 10、右 34，保留原始文本和右端省略。核对 `SC_ComboBoxEditField`，Qt 5 样式会另扣 `::drop-down` 宽度，不能再扣一次右边距。保留整个点击区，专用控件以 `QStyleOptionComboBox` 和当前样式绘制外框、底色和文字，排除系统箭头和边框拼出的实心三角。按[旧 SvgIcon](../../apps/windows/motedeck/src/motedeck/qml/SvgIcon.qml) 的 `chevron`，仅对这个图形用抗锯齿 `QPainter`。16 × 16 逻辑框距右 10、垂直居中，20 单位视图内 `(6,8) → (10,12) → (14,8)` 等比缩到 16，笔宽 1.5 同步缩到 1.2，圆端圆角、无填充，展开也向下。两份主题表用该类的 `qproperty-chevronColor` 提供弱文色，禁用同色。无有效主题时该属性无效，使用原生路径。不得为此引入 Qt SVG、外部图标或逐控件样式。
4. **弹出几何。** 在覆盖的 `showPopup()` 中保留 Qt 原列表及选择机制，通过公开的 `view()->window()` 和布局接口校正展示位置与可视区，不能依赖私有类名。在显示、布局完成及打开期间换主题时按所属顶层客户区重新计算。弹出面板含上下各 5、左右各 1 的总内距，包含边框，行内另计 7。普通短词宽度按控件宽，靠左对齐，必要时在客户区内平移。令 `N` 为行数，`H` 为客户区高，`Y` 为控件顶在该区内的坐标。用完整内容高度 `D = 28 × N + 10`，稳态面板高为 `min(D, H − 16)`。统一控件默认按可用高度展示，可在构造时以 `QWIDGETSIZE_MAX` 表示未指定上限，走未加载样式的基类路径时仍按 Qt 缺省十行处理。若调用者显式限制可见行数，还要受 `28 × maxVisibleItems + 10` 限制。用足够宽的整数计算，空模型、零可见行或面板扣去内距后无可用空间不展开。
5. **定位与滚动。** 旧非编辑列表的纵向偏移取完整内容与背景隐含高度较大者的负四分之一。该版本两色的展开背景均回落到 `popup.normal.background`，普通背景高 106。优先顶坐标取 `Y − max(106, D) / 4`，再把面板限制在客户区上、下各 8 以内。只对最终坐标取整，不能按当前行号或屏幕高度重定位。超出可视区时滚动到当前项可见，行仍高 28。用基类 `hidePopup()` 完成关闭与复位。异步几何修正须绑定控件寿命，对已关闭、销毁或新一轮弹出失效，不得抢回焦点或二次发出选择信号。
6. **交互。** 有效当前项打开时先高亮该项。展开后鼠标移动、Home、End、方向键只改变浏览行并按需滚动。点击有效选项或 Return 确认，切换到不同项时恰有一次激活和一次值变更。Esc 或点击外部取消，不触发激活和值变更，重开从已提交项开始。收起状态下方向键的正常切换仍可用。沿用 Qt 原输入和信号，不在主题过滤器内代发业务动作。空列表、整框禁用不能选择。清理时关闭弹层，不残留接收事件的独立窗口。
7. **后续边界。** C 只用可放下的普通选项。最长标签动态扩宽、推荐文案、独立生效项和额外 18 像素标记区由实际使用者在所属页面按旧行为补齐。T04d 对照[设备选择弹窗](../../apps/windows/motedeck/src/motedeck/qml/RemoteDeviceDialog.qml)验证长设备名、当前生效与待确认的区别。T04e 对照实际编辑器验证长名称和相关标记，不把推荐或生效标记加到原来没有的选择框。语音页相关项留第三阶段。

#### C3.2  普通按钮的字重与外部焦点环

- `CompactButton.qml` 的文字为 13 像素。无用途、`outlined` 和普通 `inverse` 请求 `QFont::Medium`，`flat` 请求 `Normal`，`primary` 请求 `DemiBold`。字重不随焦点、按下、悬停、禁用或主题改变。Qt 5.13.2 的 `qcssparser.cpp::setFontWeightFromValue` 将数字除以 8 取整，`qfont.h` 中三者分别为 57、50、63。公共 QSS 分别用 456、`normal`、504，直接写 500、600 会得到 62、75。给专用选择器显式限定，避免继承到无关角色。导航未选和选中分别为 `Normal / DemiBold`，外观选项为 `Medium`，保留各自字号。
- 普通按钮键盘聚焦时在外框四边向外扩 3 画 1 像素强调色细环，环外半径 11，内部透明。外框与环之间留 2 像素原底。仅焦点出现时，普通、主按钮和反色按钮仍用各自正常填色与原边线。`mdKeyboardFocus` 不得复用悬停填色或改内部边框。键盘焦点叠加悬停、空格按下分别显示相应填色并保留环。鼠标按下、失焦、隐藏、禁用或销毁时及时清除。导航及外观选项沿用自身状态规则，不套用普通按钮的外扩 3 尺寸。
- 由 `ThemeController` 的具名处理函数在 GUI 线程维护一个跟随当前按钮的透明 `QFrame`，用稳定的 `mdRole` 和三份表提供边线、圆角和主题色。框是同一顶层客户区内的非布局子控件，设 `NoFocus` 及 `WA_TransparentForMouseEvents`，不截获输入，不增设顶层窗口。对焦点按钮和框用 `QPointer`，映射至客户区并保留按钮本体的布局、命中区和内容位置。处理按钮及祖先移动、尺寸变化、滚动、换父级、可见性、用途与主题变化。不能在已遮蔽的页面或滚动视口外留下旧环。跨窗口转焦时撤去旧框，延后刷新先核对仍为本次可见焦点对象。控制器结束先撤监听和框，不保留悬空指针。首次样式失败不启用自定义环，后续失败保留上次完整状态。

## D · 诊断、依赖与验收交接 · AC-09、AC-10

B、C 在应用线程向 `ResourceObserver` 同步交付 `ResourceNotice{kind, result, error}`。三个字段分别为固定资源枚举、固定结果枚举和可选的 `ResourceError`，不接受自定义数字、字符串、路径、样式、译文、请求引用或异常文本。观察者只复制值，不重入会话，不可用时不重试、不另行输出。基础验证用记录器，单条终态本身须能辨认资源和原因，不能靠行号、前一事件或事后查询内存拼接。

| 场景 | 通知和可观察状态 |
| --- | --- |
| 中文会话 | 受理后，Widget 按 `QtWidgetsZh → ApplicationZh` 各报一次 `begin`，Service 只报后者。应用线程完成安装或撤销后，按同序每项只报一次最终结果，再发一次 `ready`。未请求的文件为 `NotRequested` 且无事件。重复启动无通知。 |
| 成功及单项失败 | 已安装为 `Installed / ok`，应用记录有已知坏条目为 `InstalledWithGaps / degraded / BadEntry`。缺失、访问拒绝、I/O、结构或装入失败、安装失败分别为 `Failed / degraded` 加下表原因。仅标准失败仍装应用。应用失败且标准已装则先撤销，标准终态 `Withdrawn / skipped / AppRollback`，不再报标准成功。若两项各自失败则保留各自原因。 |
| 无法启动、工作异常 | 任务无法启动时所有请求项均为 `Failed / degraded / WorkerStart`。单项读取抛异常仅该项 `ReadException`，另一项照常处理。整个任务抛异常无返回时全部已请求项各记 `ReadException`。遵循上述安装及撤销规则，按最终语言就绪。 |
| 英文、停止 | 英文完成只报一次 `EnglishSource / ok` 再发 `ready`，两文件均未请求。首次启动前停止无通知。启动后至终态提交前停止，取消所有本轮未提交的请求，先撤销已装译者，再按开始顺序报每个请求 `Cancelled / skipped / Cancelled`，无 `ready`。英文提前取消无文件通知。终态已提交后停止只清理，不再报加载结果。重复停止和迟到回调均无通知。 |
| X · 代理交付失败 | 真实任务的 `get` 抛出并正常交付时沿用上述工作异常。若代理交付失败，B 在停止前取到 `broken_promise` 会把各请求项记为 `ReadException` 并发一次资源 `ready`。若停止先于 B 提交终态，各项取消，不发 `ready`。已终结的项不补取消。宿主先见失败回收通知时，B 本身可能已发出尚未转送的 `ready`，须区分两层记录。任一次序均按 X 判定入口清理失败，没有本地就绪、角色初始化或业务受理，不能从资源终态推算进程结果。 |
| 样式 | `Common`、`Light`、`Dark` 分别报 `begin` 和 `ok` 或 `degraded`。公共表先读，首个失败即止，保留原样。恢复时目标主题终态为 `recovered`。成功后的同主题重复请求不反复记录。 |

`ResourceError` 是本模块的 32 位错误码，仅用于 `degraded / skipped`。下列数值由 008 定义，适配时写入 005 已有 `errorCode`，同时使用对应 `reason`。不得虚构 Windows 错误码。`begin / ok / recovered` 不带原因和错误码。

| 模块错误 | `reason` |
| --- | --- |
| `Missing=1`、`WorkerStart=2`、`Install=3` | `unavailable` |
| `Access=4` | `access` |
| `Io=5`、`ReadException=6` | `io`、`unknown` |
| `Format=7`、`BadEntry=8` | `format` |
| `AppRollback=9`、`Cancelled=10` | `cancelled` |

**真实日志接线的前置。** [005 目前的事件目录](../005-process-logging/plan.md)仅有一个 `resources.translation`。T02c 提供真实进程日志和 Qt 桥，不反向依赖 T04a。B、C 只交付以上受控值和观察者。待 T02a、T02c 与 C 齐备，由 T04c 的资源适配任务在 005 与调用方同步规格、方案和清单，独立审查后再扩展目录。约定 `ApplicationZh → resources.translation`，`QtWidgetsZh → resources.qt_translation`，`EnglishSource → resources.english_source`。后两项为拟新增事件，标准译本只允许 Widget，主动英文只允许 Widget 或 Service 报 `ok`。样式仍映射 `resources.common_style / light_style / dark_style`。同步限制角色、错误码、序列化、回读、降级输出和导出，验证后才由同一 `EventSink::trySubmit` 接收。不得提前向 005 发送未声明事件、混记两个译本或增加路径字段。未接入前只记录内存验证结论。

| 阶段 | 必要性、替代与体积影响 |
| --- | --- |
| 构建 | CMake、VS、MSVC、Windows SDK、Qt 5.13.2 与 004 同源。复用 LinguistTools 提取和生成、Qt Core XML 校验、rcc 内嵌样式，无脚本解释器、第三方 XML/QSS 解析器或新的运行库。构建工具和校验程序随开发环境使用，运行包增量为零。 |
| 运行 | 沿用 004 动态 Qt 的许可选项和 MSVC 运行库。中文新增同目录共享的一份应用 QM 和一份 Qt 中文 QM，英文无外置译本。样式与字体选择代码只进入 Widget。A 更新根 [第三方说明](../../THIRD_PARTY_NOTICES.md) 的 C++ Qt 用途、Qt 译本来源、许可材料核对与分发边界，保留原条目。发布前按实际 Qt 翻译材料核对许可和对应来源，不把开发机安装当作已获发布验收。 |
| 测试 | 沿用 `BUILD_TESTING` 下固定 GoogleTest、CTest 发现及离屏插件。新增 `motedeck_resources_tests`（`resources.`，`QCoreApplication`），扩展 `motedeck_ui_tests`（`ui.`，原 `QApplication` 入口）。不加 QtTest、Qt SVG、外部字体、语音库。测试及校验器不进入四程序链接或正式包。 |

每项用[清单](tasks.md)中的命令和独立期待值验证，先核对 004，再对比前一项同语言、同配置、同工具链的 Release 产物，区分代码、内嵌资源与外置文件。未能取得同条件基准时记录原因并补测，不能报零增量。完整发布包、干净机、多 DPI、真正 Windows 菜单及硬件验收分开记录。
