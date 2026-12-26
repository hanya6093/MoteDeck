# 008 · 界面资源任务与验收记录

对应[规格](spec.md)和[方案](plan.md)。承接 [002 T04a](../002-client-architecture/tasks.md) 与 [001 T03–T05](../001-client-conventions/tasks.md)。编号只属本清单。首轮 A、B、C 均为 `CHANGES_REQUIRED`。第二轮 A 方案通过独立复审后，A02 交付的首版代码在 A03 收到 `CHANGES_REQUIRED`。本轮 A01-R 已通过独立方案复审，A02-R 已交付。A03 复审与 A04 独立验证已在隔离副本通过，A 的主工作区同步版已通过独立复核和正式集成回归。原 A01、A02 勾选保留为历史进度。

## 分工与版本

按 [002 独立审查顺序](../002-client-architecture/plan.md)分配。主代理只调度和管理。每一项分别由五个不同岗位承担，原始设计和独立方案审查各用一位 `gpt-6.3-astra xhigh`，实施、全新独立代码审查、另一位独立验证各用一位不同的 `gpt-6.2-sol xhigh`。全部默认速度，不启用 1.5 倍。不得自批、兼任或把实施者自查写成独立验收。

- A、B、C 均有专属 AC、改动范围、方案审查、代码审查和验证。可以提前分别审查三项设计。每项只有本版方案 `PASS`、直接前置已独立验证才可实施，只有本版代码 `PASS` 才能开始该项独立验证。已审版本变化时回到受影响的最早环节，后续结论不得继承。
- 三份设计文档与实现分开提交。A、B、C 的实现分别独立提交，每项包含自己的测试和必要构建接线，均须可单独验收。A 不依赖 B、C，B 不依赖 C。后项不得提前修改前项的待审文件。交接时列出提交号，或基准提交及本项全部新增和修改文件的相对路径、逐文件 SHA-256 及内容摘要。共享文件按本次前后版本说明差异，验证者核对同版再执行。只追加记录不改变已审技术范围。未获提交授权时仍分别交付文档、A、B、C 的独立清单，不执行提交。
- 每轮记录人员、日期、版本、问题、证据及修订。审查结论仅用 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。需修改时补复现、AC、方案与任务，独立复审后再改代码并重验，记录受影响的正常回归。阻塞时列解除条件，其他独立任务可继续。不得以本项一处通过代替另一项、真实集成或第二阶段结论。

## 第一阶段 · 三个独立交付

下列路径相对 `apps/windows/motedeck-cpp/`，根目录文件另注。实施项的验证方法供交付核对及下一轮执行，实际独立验证只由各 04 项承担。

### A · 001 T03 翻译工具与词条

- [x] A01 · AC-01、AC-02、AC-03、AC-10 · 前置为三份文档及 [004 工程契约](../004-build-skeleton/plan.md)。独立审查规格 A、方案 A/D、下方 V0/V1/V4 和 A 的修改清单。对照旧文本及本机 Qt 工具，核对受控前缀、提取范围、单一生成者、部署、非回写和许可边界。输出本版 A 审查意见与证据，只有 `PASS` 才交 A02。
- [x] A02 · AC-01、AC-02、AC-03、AC-10 · 依赖 A01 和 [004 T07](../004-build-skeleton/tasks.md)。修改客户端 `CMakeLists.txt`、`cmake/Translations.cmake`、`src/app/resources/text.h` 及同目录 `catalog_guard.h/.cpp`、`translations/`、`tools/translations/`、`tests/CMakeLists.txt`、`tests/resources/` 和根 `THIRD_PARTY_NOTICES.md`。交付构建选项、词表、显式提取、QM 部署前结构检查、单一部署规则、全新对照编译与校验器、独立期待表和 `resources.` 测试。逐目标核对 V1 的依赖及输出，确认无 B/C 接线、普通目标写 TS 或测试工具进入运行包，提交本版清单待审。
- [x] A01-R · AC-01、AC-03、AC-05 · 前置为首版 A03 意见和本轮三份文档。独立复审方案 A2–A4、B2 与本页 V1-R、F01/F02，逐项核对下表 AC3-1 至 AC3-3 以及空白夹具的处置。记录本轮版本、意见及边界，只有本版方案 `PASS` 后才可启动修订实施。
- [x] A02-R · AC-01、AC-03、AC-10 · 依赖 A01-R。仅在原 A02 的 15 项清单内修改必要文件。使用现有 `cmake/Translations.cmake`、`cmake/CheckTranslations.cmake`、`tools/translations/`、`src/app/resources/catalog_guard.*` 和 `tests/resources/`，交付共用提取判定、维护原子写入、停用项处理和占位符回归。按 V1-R 复核三项差异，保留原 17 条词表与全部初版摘要，另列本轮全部文件及变化，仍不接入 B/C。
- [x] A03 · AC-01、AC-02、AC-03、AC-10 · 首轮依赖 A02，复审依赖 A02-R。全新 Sol 独立审查 A02 全部文件、Windows 多配置与单目标构建、校验失败出口、测试期待值及 V4 防护。复审逐条核对方案 A、V1-R 和首轮意见，记录结论和版本，当前代码 `PASS` 才交 A04。
- [x] A04 · AC-01、AC-02、AC-03、AC-10 · 依赖 A03。另一位 Sol 在本版执行 V0、V1 和 V1-R，核对无 B/C 也能构建、校验、独立运行测试。回填 A 审查和四条 AC 证据。两语言双配置通过且范围可单独提交才交 B02，集中异常留 V4。

### B · 001 T04 Widget 与 Service 语言加载

- [ ] B01 · AC-04、AC-05、AC-09、AC-10 · 前置为三份文档、A 的词条和部署契约。独立审查规格 B、方案 B/D、V0/V2/V4。核对角色、首个消费者、线程、早停、译者与字节所有权、005 结果映射及 004/后续入口的接合点。记录独立意见，当前设计 `PASS` 才交 B02。
- [ ] B02 · AC-04、AC-05、AC-09、AC-10 · 依赖 B01、A04。修改 `src/CMakeLists.txt`、`src/app/resources/`、`src/app/widget_main.cpp` 和 `service_main.cpp`、`tests/CMakeLists.txt`、`tests/resources/` 及 UI 测试源。交付 A4 运行守卫、读取和任务启动接口、可替换的安装注册器、标准按钮上下文适配、会话与结果、受限观察者、两入口顺序、Core 与离屏测试。以 V2 检查先装译者后取词、英文不读盘、逆序销毁及异常出口。保留 A 的可用性、004 隐藏窗口及已接入的入口生命周期，交付独立清单。
- [ ] B03 · AC-04、AC-05、AC-09、AC-10 · 依赖 B02。全新 Sol 独立审查 B02、已审 A 接口和 V2/V4 的期待值，重点核对无界面线程等待读盘、旧通知失效、无路径回退、无日志自由字段、无 Service GUI 链接。附版本和逐项意见，只有 `PASS` 才交 B04。
- [ ] B04 · AC-04、AC-05、AC-09、AC-10 · 依赖 B03。另一位 Sol 复核同版，执行 V0、V1 回归及 V2。分别记录两种应用入口、Core 菜单取词、Widget 离屏与声明的诊断结果。语言和生命周期均通过且可单独提交才交 C02，实际托盘和真实日志仍留 V5。

### C · 001 T05 共享 QSS 与三种外观

- [ ] C01 · AC-06、AC-07、AC-08、AC-09、AC-10 · 前置为三份文档及 A、B 的资源和入口契约。独立审查规格 C、方案 C/D、V0/V3/V4，逐项对照 Tokens、旧控件与测试。核对静态资源链接、系统色来源、切换与保留旧样式、禁用反馈及下游页面边界。记录独立意见，当前设计 `PASS` 才交 C02。
- [ ] C02 · AC-06、AC-07、AC-08、AC-09、AC-10 · 依赖 C01、B04。修改客户端和 `src/CMakeLists.txt`、资源编译所需 `cmake/`、`resources/motedeck_styles.qrc`、`resources/styles/`、`src/ui/`、`src/app/widget_main.cpp`、`tests/CMakeLists.txt` 和 UI 测试源。交付应用参数隔离、静态资源注册、受控读取、主题控制器、实例提示色、字体与控件状态及独立入口和离屏夹具。按 V3 对照各类控件及禁用状态，核对入口不增加产品样例和真实配置读写，提交独立版本清单。
- [ ] C03 · AC-06、AC-07、AC-08、AC-09、AC-10 · 依赖 C02。全新 Sol 独立审查 C02 全部接线及测试。核对静态库优化、字号和外框、QSS 状态优先级、调色板反馈、首次失败及恢复、无逐控件样式或语音路径。对照 V3/V4 给出本版结论，只有 `PASS` 才交 C04。
- [ ] C04 · AC-06、AC-07、AC-08、AC-09、AC-10 · 依赖 C03。另一位 Sol 同版执行 V0、V1、V2 回归和 V3，分别保留中英文、跟随系统两种底色、固定浅深、禁用控件和两配置的证据。通过且可单独提交后汇总 008 第一阶段结果，向 002 T04a 和 001 T03–T05 交回已验证范围。未实测的集成、异常、发布项继续单列。

## 验证方法

### V0 · 每项分别执行的构建与回归

仅在该项代码独立审查通过后，由独立验证人在根目录新 PowerShell 会话执行。按 [004 清单 A](../004-build-skeleton/tasks.md) 核对分支，设置 `QT5_ROOT`、临时 Qt PATH 和离屏插件路径，准备同一 `$options` 数组，含 `-S .`、VS 2022 x64 v143、首个 Qt 前缀、`BUILD_TESTING=ON` 及按需的本地固定归档。每项使用新的独立构建树。记录 CMake、CTest、SDK、MSVC、Qt 与工具位置的脱敏摘要。对照获审文件清单检查前后版本。

```powershell
$source = 'apps/windows/motedeck-cpp'
$ts = Join-Path $source 'translations/motedeck_zh_CN.ts'
$tsHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $ts).Hash
$tsTime = (Get-Item -LiteralPath $ts).LastWriteTimeUtc
$run = Join-Path '.build' ('t04a-' + [guid]::NewGuid().ToString('N'))
foreach ($language in 'zh_CN', 'en') {
    $build = Join-Path $run $language
    $argsForLanguage = @($options)
    if ($language -eq 'en') { $argsForLanguage += '-DMOTEDECK_DEFAULT_LANGUAGE=en' }
    cmake -B $build @argsForLanguage
    if ($LASTEXITCODE -ne 0) { throw "$language 配置失败" }
    foreach ($mode in 'Debug', 'Release') {
        cmake --build $build --config $mode --parallel --verbose
        if ($LASTEXITCODE -ne 0) { throw "$language $mode 构建失败" }
        cmake --build $build --config $mode --target motedeck_check_translations --verbose
        if ($LASTEXITCODE -ne 0) { throw "$language $mode 译文校验失败" }
        ctest --test-dir $build -C $mode -N
        if ($LASTEXITCODE -ne 0) { throw "$language $mode 发现失败" }
        foreach ($group in 'core', 'buttons', 'resources', 'ui') {
            ctest --test-dir $build -C $mode -R "^$group[.]" --output-on-failure --no-tests=error
            if ($LASTEXITCODE -ne 0) { throw "$language $mode $group 测试失败" }
        }
        ctest --test-dir $build -C $mode --output-on-failure --no-tests=error
        if ($LASTEXITCODE -ne 0) { throw "$language $mode 全量失败" }
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $ts).Hash -ne $tsHash -or
            (Get-Item -LiteralPath $ts).LastWriteTimeUtc -ne $tsTime) {
            throw '普通构建、校验或测试写入了仓库 TS'
        }
    }
}
git diff --check
if ($LASTEXITCODE -ne 0) { throw '变更格式检查失败' }
git status --short --branch
```

核对每个已交付组的发现列表和数量，无跳过、超时或零断言。A 开始增加 `resources.`，B、C 向适用组追加。使用 004 的 `motedeck_add_test`、`target_sources`、自定义入口和 `PRE_TEST` 发现方式，测试先初始化 GoogleTest 再创建本进程唯一应用对象，UI 测试先设离屏平台。无额外全局测试应用。除 Qt 离屏用例外，实际入口只做[004 清单 C](../004-build-skeleton/tasks.md)的正常启动与退出检查。如已接入 T02c，改执行其隔离入口检查，保留共用的资源首建和清理断言。所有测试只用合成数据与临时目录，禁止访问用户配置、真实硬件和输入。

保留两语言、两配置下的目标图、编译和链接日志、四程序及 Release PDB 清单。用 `dumpbin /dependents` 分别核对依赖，比较同条件四个 Release 程序和 `bin/Release/translations/` 的逐文件字节差，两个程序共享的 QM 只计一次。测试目录、校验器、构建工具和 PDB 不计入运行体积。复核 C++ 英文源码、具名回调、无长期测试分支、`BUILD_TESTING` 隔离及第三方说明。检查新增文件的格式和源树，不能仅依赖 `git diff` 查看未跟踪文件。

### V1 · A 提取、部署和词条

1. 核对 V0 未指定语言的缓存确为 `zh_CN`。普通中文构建从仓库 TS 生成 QM，执行部署前只读预检，无自动更新或独立提取。显式检查的独立提取覆盖 `src/`，对照[方案 A2](plan.md)逐项核对 17 条初始双语词及全部现有有效键。核对同一 Qt 工具和参数生成独立对照 QM，检查有效数量、TS 双向覆盖、占位符、整份字节比对和应用 QM 回读。不得只看 `lrelease` 的退出码。
2. `resources.Catalog.SourceAndDeployment` 使用独立英文、中文期待表，调用实际取词函数核对未安装前的英文及 `Open MoteDeck`。中文从测试程序旁取两份 QM，通过 A4 后加载同一字节快照，直接用 `QTranslator::translate` 核对每个上下文及参数，另查标准上下文 `QDialogButtonBox` 的 `Cancel` 为“取消”。这只验证 Qt 原件，不能代替 V2 的真实按钮。英文普通运行目录无两份中文 QM。默认中文以 `Get-FileHash -Algorithm SHA256` 分别核对 bin 和 tests 中应用译本与生成文件、标准译本与 P 中原件一致。覆盖 Debug、Release 且目录未重复嵌套配置名。
3. 用 V0 的 `$options` 分别在两个全新中文构建树配置，逐个运行 `cmake --build $single --config Release --target MoteDeckWidget --parallel` 和 `cmake --build $single --config Release --target MoteDeckService --parallel`，每树只建对应一个目标，未建另一程序前核对其运行目录已有两份 QM。再建同一目标，源稿和部署内容不变。核对共享目标只有一个生成者。
4. **仅在复制的当前受审源码中**运行维护命令。副本包含本次未提交的源文件，排除 `.git`、构建目录和用户数据。由副本配置独立 `$copyBuild`，执行 `cmake --build $copyBuild --config Debug --target motedeck_update_translations`，检查有效词条与上下文不变。向副本的生产头、C++ 和可译 UI 各添加一个唯一英文样例，再显式更新，仅这三项新增为待翻译。填入合成译文后执行 `motedeck_check_translations`，三条都已编入副本 QM。原目录 TS 哈希和时间始终不变。禁止用仓库原稿执行此维护验证。

### V1-R · A03 首轮发现的定向回归

以下为本次修复的必要回归，使用 V1 的独立源码副本和同一 Qt 前缀，保留原版 15 项文件交付记录。A04 在代码复审通过后分别记录每个用例、命令、实际退出码及前后文件摘要。第二阶段的集中故障及真正显示回退仍按 F01/F02 执行。

1. **AC3-1 · 占位符。** 在现有 `resources.` 测试组用 GoogleTest 覆盖共用 `matchingPlaceholders`，按 Unicode 码位构造非 ASCII 数字。以 `Open %1` 为源文，分别在保留 `%1` 的译文中追加 `%０`、`%２`、`%L２`、`%1２`、`%２1`，每项都应拒绝。核对纯 ASCII 的 `%0`、`%01`、`%100` 也不能通过。保留普通 `100%`、`%%1`、合法换序和 17 条原件的正例。用含 `%1` 和 `%０` 的副本执行 `motedeck_check_translations`，即使两份 QM 相同也应因非法参数失败。恢复后检查通过，原有效菜单结果仍为“打开MoteDeck”。
2. **AC3-2 · 部分提取。** 在副本 `src/` 新增一个没有可译文本、XML 故意不完整的 `.ui`。用同前缀 `lupdate`、A2 选项向独立空路径提取，记录工具原始退出码、标准错误及是否仍产生 17 条参考词。须复现工具返回 0 同时报告 UI 错误，再分别执行 `cmake --build $copyBuild --config Debug --target motedeck_check_translations` 和同配置的 `motedeck_update_translations`。两目标均须明确因提取诊断失败，不能以其他步骤失败代替。每次前后比对副本原稿 SHA-256 与 `LastWriteTimeUtc` 不变。改成有效 UI 后重跑两者通过，V1 第 4 项新增和补译仍正常。
3. **AC3-3 · 停用词条。** 在副本 TS 的已有上下文中添加独立的历史消息，分别用 `type="obsolete"`、`type="vanished"`，其 `translation` 同时带 `variants="yes"` 和两个 `lengthvariant` 子项。完整性检查仍只统计原 17 条，保留的历史项不改变生成 QM。再单独把现有有效词条的正文换成同样的长度变体结构，不改键和上下文，确认检查以有效译文形式错误失败。恢复原稿后重跑通过。

### V2 · B 取词与生存期

用两个测试进程分别验证，保持 004 的平台设置。各组在 `QLocale::setDefault` 模拟中文、英文区域的独立用例中运行，临时更改工作目录会自动恢复。结果只证明进程级选择，真实系统语言矩阵归 V4。

| GoogleTest 计划名 | 刺激和断言 |
| --- | --- |
| `resources.TranslationSession.ServiceBeforeMenu` | 创建 `QCoreApplication`，使用真实部署文件，先连具名就绪槽再启动。槽中首次读取全部托盘词，销毁并重建取词对象。中文含“打开MoteDeck”“服务启动中…”“重新连接”“完全退出”，英文按 A2 原文代入。打开菜单无多余空格或残留 %1。只读取应用译本或英文零次。无 GUI 或原生托盘实例。 |
| `ui.TranslationSession.WidgetBeforeWindow` | 创建唯一离屏应用，在就绪通知后首次创建并显示最小窗口，在构造时取导航、选择和主题词。逐项核对先标准后应用的读取顺序、实际译文。创建真实 `QDialogButtonBox(QDialogButtonBox::Cancel)` 并读取 `button(QDialogButtonBox::Cancel)->text()`，中文为“取消”，英文为 Cancel。注销后新建同种按钮为 Cancel，不能只查旧上下文。重复 `start` 被拒且通知恰一次。关闭重建小窗仍同文，消费者销毁后 `stop`，查询回英文。 |
| `resources.TranslationSession.Lifecycle`、`ui.TranslationSession.Diagnostics` | 记录器和只读源只在测试存在。核对正常读取不在应用线程，装卸与通知在应用线程，改变工作目录不影响正式来源。英文即使测试源可返回中文也零读取。核对 D 的资源标识、顺序及次数。中文 Widget 两次开始、两次终态，Service 各一次，英文只有一次 `EnglishSource / ok`。每次受理在终态之后恰好一次就绪。无自由字段。无观察者时结果等价。重复停止无重复就绪或卸载。 |

异步用例由测试事件循环驱动，使用有界单次超时并将超时视为失败，不靠固定睡眠。按 V0 核实真实入口也使用同一会话，Widget 建窗及骨架退出不能抢先，Service 无 Widgets 导入。原生托盘、后台和故障注入不由这些用例代替。

### V3 · C 离屏画面与操作

在 `motedeck_ui_tests` 的同一应用内使用测试专属窗口和对话框。每个用例销毁自己创建的控件，再按逆序释放控制器和译者，恢复测试前的环境。仅用 Qt 5 已有事件、布局、绘制和字体度量接口。捕获并统计 Qt 样式解析、未知属性和资源告警，出现即失败，不打印原始消息。断言用独立常量和合成数据，不能只查 QSS 字符串存在。

| GoogleTest 计划名 | 通过条件 |
| --- | --- |
| `ui.Theme.WidgetArguments` | 用独立测试子进程在创建唯一离屏应用前调用与正式入口共用的 `WidgetArguments`，检查程序名及普通参数原序保留，四种样式拼写、缺值与重复项均剔除且末尾指针为空。夹具由自定义测试入口的专用子进程分支在创建应用前处理，不向生产程序添加开关。 |
| `ui.Theme.ResourcesLinked` | 先执行与正式入口相同的注册路径，从链接成品访问三份非空别名。首用 Qt 默认状态，应用后全局样式只有公共表和当前主题。Debug、Release 均能离开源码目录运行，新增子控件和弹窗沿用同一外观，无控件私设样式。 |
| `ui.Theme.SystemAndOverrides` | 无值、0、1、2 和未知模式分别输入。对真实应用对象通过 `QMetaObject::invokeMethod` 在 GUI 线程触发 `paletteChanged(QPalette)` 信号，检查调用成功，模拟活动色黑、白并反转，核对跟随变化、显式固定、恢复跟随取最新色、同模式重复幂等。独立判定函数以归一化分量 0.5 精确核对等号取浅，另测低于和高于阈值。不直接调用控制器槽替代信号。全程 `Qt::AA_SetPalette` 与应用初始未设置状态一致，无全局 `setPalette`。现有、后建输入和弹窗的提示色随切换更新且不破坏其他状态。再次发相反的活动色仍能更新，无递归。对每次切换记录请求、结果、实际主题及 D 事件。 |
| `ui.Theme.SharedControls` | 中英文分别在同一逻辑 DPI 显示方案 C3 全部控件及一组同用途弹窗控件。调用布局和事件处理后，通过焦点、调色板、字体和离屏渲染比对状态。核对面板及文字颜色、控件外框、选项高度、边线宽度、字体可用性和字形边界。取非边缘纯色点，透明度按实际底色合成，8 位通道仅允许舍入差 1，文字避开抗锯齿像素。相同用途呈现一致。 |
| `ui.Theme.InteractionAndDisabledVoice` | 投递鼠标进入、按下、抬起及键盘 Tab、反向 Tab、空格、快捷键，选列表项、勾选框、输入并选择文字、打开下拉、滚动。核对适用的视觉反馈和启用控件正向动作次数。语音样例可见、灰显、焦点跳过、动作计数始终 0。切换主题后已输入内容、当前项、焦点、勾选与禁用不变。 |
| `ui.Theme.NoInlineStyles` | 以受审生产文件清单检查样式写入点仅应用级控制器，通用样式只来自三份表。核对普通目标无演示控件、额外 UI 工程或语音资源。可用静态检查步骤代替本条测试名，记录具体检查项与结果。 |

保留合成界面在同一 DPI 的裁剪图或脱敏渲染记录，标明语言、模式、实际明暗、字体、状态及旧文件对应位置。主窗口、实际导航竖条、全部页面、应用编辑、真实麦克风热点和托盘没有在本夹具中验收。

## 后续验收和记录

### V4 · 第二阶段异常与回归

以下测试按 [001 T10](../001-client-conventions/tasks.md) 独立细化、审查、实现及验证。只在隔离副本或测试替身注入，不能损坏 Qt 安装、真实配置或本次受审源码。每次故障后恢复正常输入并重跑受影响的 V0–V3。第一阶段代码审查必须检查这些保护逻辑。

- [ ] F01 · AC-01、AC-02、AC-03、AC-10 · 前置 A04。扩展工具与隔离目录测试，交付以下失败点、恢复和 V0/V1 回归证据。
  1. 在副本独立尝试非法和空语言、语言树冲突、错误工具前缀、缺译稿、缺 Qt 文件和不可写输出。核对相应配置、生成或复制明确失败。修复后仅改译稿而不重链程序，检查新 QM 与部署逐字节一致。
  2. 逐项改为缺失、空白、未完成、重复、失效、复数错误及占位符缺少、重复、换号，校验应失败。仅调换占位符顺序、非活动旧项应通过。给同一源文另加带消歧注释的键，验证漏译或漏键不能用默认注释的译文通过。
  3. 先编含一个额外有效键的旧稿，随后仅删除这一键，其他值不变。直接以旧 QM、当前参考 TS 和仓库 TS、同版新鲜对照 QM 调 `--check`，必须非零。替换为当前 QM 后重跑通过，不能让构建系统先替换待验旧文件。
  4. 在 TS 副本中加入依赖，用同版工具生成含依赖块的 QM。分别把含依赖的 TS、含依赖的应用 QM、含依赖的标准 QM 交给预检和显式检查。逐个隔离变量，令工作目录存在该依赖译本，仍应在 Qt 加载前拒绝。另测重复块、截断、越界记录、无效索引和尾随数据。恢复合法文件后重跑通过。
  5. 重跑 V1-R，增测源文与译文两侧各自和同时出现非规范数字、带 `L` 的混合编号及其他 `digitValue()` 有值的数字。给停用变体放入缺参数的旧文案应仍跳过。停用正文中有禁用依赖、外部实体或 XML 不闭合均须拒绝，后续有效词条仍须检查。
  6. 对已枚举的 UI 文件以独占句柄阻止读取，保留工具退出 0 仍报错的证据。分别检查完整性和维护失败。再给维护用的副本译稿加入与提取参数不符的源语言，验证独立提取成功、合并时发生诊断也拒绝发布。分别模拟候选无效、原稿与快照不一致、原稿允许读取但不允许替换。最后一项先在源码副本新增一个有效词条使候选确有变化。每次失败前后核对当时的原件字节和时间不变、无部分覆盖，解除条件后重新提取、更新、补译并检查成功。
- [ ] F02 · AC-04、AC-05、AC-09 · 前置 B04，桌面另需 I02。扩展 `tests/resources/` 与离屏测试，逐项核对下列结果、D 通知表、单项错误和 V2 回归，留存独立证据。
  1. 分别移除、拒绝、截断两份 QM。用 F01 含依赖的两个文件分别覆盖标准或应用副本，工作目录另放有效依赖译本和同名短文件。记录每个 ID 的读取与传给加载器的次数，被拒的输入不得调用 Qt 加载或触发外部译本。应用失败时全英文。仅标准失败时应用仍中文。两种情形下 V2 的实际按钮均为 Cancel。
  2. 用同版工具生成仅省略一条、仅含空白字符或参数错误的应用 QM 副本，覆盖 V1-R 的全角和混合写法。空白夹具在 `translation` 内明确填入三个 U+0020，核实该记录的译文长度为 6 字节。空白和错参应为 `BadEntry`，缺条则正常未命中。逐项核对只有该条回到英文，菜单为 `Open MoteDeck`，无参数残文，其他中文和标准“取消”仍可用。另用空 `<translation/>` 观察实际长度标记，若为 `0xffffffff` 则必须是 `Format`，整份回退且不调用 Qt 装入。若工具生成正常零长度，另用受控的空值标记副本核对 `Format`，不得混作空白正例。测试不绕过正式加载守卫。
  3. 用 `CatalogLoader` 替身拒绝启动、延迟交付或整份失败，`CatalogSource` 分项抛异常，`TranslatorRegistry` 在有效译本安装前或注册后模拟失败。验证应用失败撤销标准译者、终态只有一次、无残留指针。分别在开始前、读取中、安装时及就绪后停止并重试停止。应用线程按 D 核对每个资源和错误码、英文主动选择、没有迟到就绪或重复移除，日志缺席仍清理完毕。
  4. 在真实中文和英文 Windows 分别运行两种构建，核对首屏、真实对话框和菜单。与进程区域模拟分列。
- [ ] F03 · AC-06、AC-07、AC-08、AC-09 · 前置 C04，多 DPI 页面另需 I02。扩展 UI 测试与受控 `StyleSource`，交付下列实测及 V3 回归证据。
  1. 用 V3 同一构造路径和临时外部 QSS 诱饵，在新测试进程逐项传入 `-stylesheet path`、`--stylesheet path`、`-stylesheet=path`、`--stylesheet=path`、重复项及含空格路径。核实传给 Qt 的参数中没有这些项。触发实际应用样式初始化，检查首次内嵌读取前与强制首次读取失败后 `styleSheet()` 为空，控件呈现与无参数的 Qt 默认对照一致，未应用诱饵。正常应用后仅有两份内嵌表。
  2. 分别令三表缺失、不可读、空、UTF-8 无效或字节变动。检查失败保留旧表、字体和控件值，同请求重试恢复及一次恢复事件。在样式副本故意产生源语法错误，确认渲染告警检查能检出，修正后重跑。
  3. Windows 100%、125%、150% 缩放下对照两种语言和三种模式，记录字体、文字边界、焦点和禁用区域。真实系统明暗切换单列 Windows 版本、切换前后活动 `Window` 色、`paletteChanged` 是否到达、实际主题、后建输入提示色及控件状态。若 `COLOR_BTNFACE` 未变，记录平台观察与未覆盖项，不用离屏信号模拟替代实际变色证据。

### V5 · 真实接线、桌面与发布

- [ ] I01 · AC-04、AC-05、AC-06、AC-08、AC-09 · 依赖 B04、C04、002 T02a/T02c。T04c 先同步 005 和入口规格、方案、任务并独立审查，按 D 扩展受控事件目录及适配器，复用 005 接收端。仅在此契约通过后核对 Debug、Release 真正启动、过滤和清理记录。分别验证两译本成功、缺失、任务不可用、安装后撤销、样式恢复、日志不可用。屏蔽前后行，单条终态仍须辨认具体资源、结果和适用模块错误码。复核普通日志、降级输出和导出不含合成敏感值。集中故障与 F02、F03 同步。不得以观察者结果代替实际适配验收。
- [ ] I02 · AC-01、AC-04、AC-05、AC-06、AC-07、AC-09 · 依赖 A04、B04、C04 和相应 T04b–T04f 交付。由 001 T06、002 T11 在同一 DPI、主题、档案和配置下对照 v0.4.9，分别检查冷启动、隐藏重开、实际托盘、外观读取与保存、未连接与连接、设备选择、按键编辑、弹窗及禁用语音导航和两页麦克风热点。保持 14 键可操作。模拟、离屏、Windows 桌面、遥控器分别留证，实机未做标待实测。
- [ ] I03 · AC-02、AC-03、AC-10 · 依赖 C04，关闭测试复核随 002 T13，正式包另需 001 T08。按 [002 的关闭测试命令](../002-client-architecture/tasks.md)用新目录分别配置两种语言，显式指定 `-DBUILD_TESTING=OFF`。构建 Release 并执行 `cmake --build $build --config Release --target motedeck_check_translations --verbose`。应正常重新提取、独立编译并核对产物，未获取或链接 GoogleTest。隔离副本故意缺一译项时显式目标须失败，恢复后重跑。发布前复核相同检查、中文部署、英文无中文运行要求、四程序依赖、许可材料、解包和压缩字节差、无开发工具 Windows 启动及样式。缺项不能用开发机结果代替。

上述项目留在所属阶段和功能的独立验收中，不作为 A04、B04、C04 的前置。第三阶段语音相关翻译、样式与真实操作由 001 T09 和 002 T12 另行验收。

### 逐轮审查记录

首轮设计 `t04a_design`，2026-12-27，起草时为 `cd2a5d9`，交审基准为已落地 004 的 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。相对文件清单为本目录 `spec.md`（目标、边界和 AC）、`plan.md`（A–D）、`tasks.md`（任务、V0–V5 与证据）。首轮各文件精确摘要随交审清单提供。按下表逐轮追加，保留旧记录。

| 项目与版本 | 方案独立审查 | 实施交付清单 | 全新 Sol 独立代码审查 | 另一位 Sol 独立验证 | 问题、修订及复核 |
| --- | --- | --- | --- | --- | --- |
| A 首轮，A1–A3 及 D | `review_008`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 | R1–R3、R7 |
| B 首轮，B1–B2 及 D | `review_008`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 | R1、R3、R4、R7 |
| C 首轮，C1–C3 及 D | `review_008`，2026-12-27，`CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 | R5–R7 |
| A 第二轮，A1–A4、D、V0/V1、F01/I03 | `review_008`，2026-12-27，`PASS`。基准 `e2f511f`，二审摘要见下文。 | `implement_008a`，2026-12-27，[A02 实施交付清单](#a02-实施交付清单) | `code_review_008a`，2026-12-27，首版 `CHANGES_REQUIRED` | 未启动 | 二审确认 R1–R7 的设计处置。T04c/I01 真实日志接线前按计划复审。 |
| A 本轮，A2–A4、B2 夹具、V1-R、F01/F02 | `review_008`，2026-12-27，`PASS`。审查基准和三份摘要见下。 | `implement_008a`，2026-12-27，[A02-R 实施交付清单](#a02-r-实施交付清单) | `code_review_008a`，2026-12-27，隔离版及主工作区同步版 `PASS` | `verify_008a`，2026-12-27，隔离副本及主工作区 `PASS` | [隔离验证](#a03-复审与-a04-独立验证)及[主工作区正式集成回归](#a04--主工作区正式集成回归)。 |
| B 第二轮，A4、B1–B2、D、V2、F02/I01 | 待复审 | 待实施 | 待交付 | 待验证 | 待填 |
| C 第二轮，C1–C3、D、V3、F03/I01 | 待复审 | 待实施 | 待交付 | 待验证 | 待填 |

首审版本为上表基准 `e2f511f`，本目录 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位依次为 `0A4B8AF24299`、`A0594DB47216`、`29D20413A969`。第二轮由 `t04a_design` 于 2026-12-27 修订同目录三份文档，进入复审时的 SHA-256 前 12 位依次为 `2DC2B0F94442`、`C98C854F27D2`、`3206E4A8FAFE`。下表保留首轮意见和第二轮的设计处置。

| 意见 | 首轮问题 | 本轮处置与验证点 |
| --- | --- | --- |
| R1 | 标准原件的上下文与实际按钮不一致 | AC-04、05，A1/B2 限定 Cancel 适配。V1 验原件，V2/F02 读取真实按钮。 |
| R2 | 只回读有效键会漏过仍含已删除词的旧 QM | AC-03，A3 增加独立编译与字节比对，F01 验仅多旧词和默认注释回退，I03 验关闭测试。 |
| R3 | 内存加载仍会查依赖，损坏和占位符判据不足 | AC-03、05，A3/A4 限定两类输入，B2 单条回退。F01/F02 分别核对依赖块、工作目录诱饵和错参。 |
| R4 | 单条日志不能归因，失败与早停难以注入 | AC-09，B1/B2 与 D 明确替身、资源、错误和终态次数。V2/F02 核对结果，I01 合并前需同步 005 契约。 |
| R5 | 应用构造时可能已加载外部样式 | AC-08，C1 构造前隔离参数，V3/F03 核对真实初始化和诱饵。 |
| R6 | 全局调色板设置会影响跟随系统 | AC-06、07，C2 限定输入实例，V3 用真实信号接线，F03 分列 Windows 颜色变化。 |
| R7 | 提交边界表述可选 | 本页明确设计与实现分开、三项实现各自提交及未获授权时逐项交付清单。 |

### A03 首轮代码审查与本轮设计处置

`code_review_008a` 于 2026-12-27 审查隔离副本 `.build/work-008a` 的首版 A02 清单。基准 `e2f511f`，`spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位依次为 `2DC2B0F94442`、`C98C854F27D2`、`254CDB93DCA2`，实施文件为下方原交付清单的 15 项。结论 `CHANGES_REQUIRED`。本轮 `t04a_design` 只修订三份文档，精确摘要随交审清单提供。下表为修订要求，代码仍待修改，不能沿用上轮通过结论。

| 意见 | 首版复现条件及定位 | 本轮契约和回归 |
| --- | --- | --- |
| AC3-1 · AC-03、AC-05 | `catalog_guard.cpp` 只识别 ASCII，`%０` 可抢先消耗参数，留下 `%1`。 | A3/A4、B2 共用规范编号检查。V1-R 第 1 项，F01、F02 检查构建拒绝与按条回退。 |
| AC3-2 · AC-01、AC-03 | `CheckTranslations.cmake` 只看退出码与文件存在，`Translations.cmake` 直接向原稿提取。生产 UI 输入错误仍可能得到部分词条。 | A2 共用诊断判定、独立参考和合并副本，原子替换。V1-R 第 2 项及 F01 第 6 项。 |
| AC3-3 · AC-03 | `ts_catalog.cpp` 在排除停用项之前按有效译文解析历史长度变体。 | A3 先分辨状态，所有令牌保留全局约束。V1-R 第 3 项及 F01 第 5 项。 |
| 夹具澄清 · AC-05 | Qt 可把空译文写成空值长度标记，无法作为单条空白用例。 | A4 区分 `BadEntry` 与 `Format`。B 运行回退在 F02 第 2 项单列。 |

每格记录代理、日期、版本、方法、结论或进度和脱敏证据链接。每条 AC 另填测试名或操作、实际命令、语言、配置、环境、结果和未通过原因。未执行项不得勾选。

| AC | 第一阶段独立验证 | 后续集成、异常及发布 |
| --- | --- | --- |
| AC-01 | A04 V0/V1/V1-R 隔离和主工作区验证通过 | F01、I02 待验证 |
| AC-02 | A04 V0/V1 隔离和主工作区验证通过 | F01、I03 待验证 |
| AC-03 | A04 V1/V1-R 隔离和主工作区验证通过 | F01、I03 待验证 |
| AC-04 | B04 V2 待验证 | F02、I01、I02 桌面待实测 |
| AC-05 | B04 V2 英文与生存期待验证 | F02、I01 回退待验证，I02 桌面待实测 |
| AC-06 | C04 V3 待验证 | F03、I01、I02 待验证 |
| AC-07 | C04 V3 待验证 | F03、I02 桌面及遥控器待实测 |
| AC-08 | C03 防护待审，C04 V3 完整样式待验证 | F03、I01 异常及恢复待验证 |
| AC-09 | B04 V2、C04 V3 记录器待验证 | F02、F03、I01、I02 真实诊断待验证 |
| AC-10 | A04 V0 隔离和主工作区验证通过。B04、C04 待验证 | F01、I03 体积和干净机待验证 |

### A02 实施交付清单

基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`，开发前置为 004 T07 的 `d706b70 / e2f511f` 通过记录。未提交交付位于 `.build/work-008a` 的 detached 工作树。方案文件沿用二审摘要，任务文件只更新 A01、A02 的交付和审查记录。以下 SHA-256 对应本项全部 15 份实施文件，共享文件以上述基准比较。

| 仓库相对路径 | SHA-256 | 本次内容 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/CMakeLists.txt` | `23B6087070BD633DB51614AFD33C5B0E5E6441B50D89B604BC1AFE9B83DEED39` | 加入翻译目标、中文部署前置和构建树语言标记。 |
| `apps/windows/motedeck-cpp/cmake/Translations.cmake` | `971005DEDBAFAF4650D7903F12257CA76651B2A849F707392298FD6A574012CB` | 验证 Qt 工具来源，声明维护、生成、核对和部署目标。 |
| `apps/windows/motedeck-cpp/cmake/CheckTranslations.cmake` | `8240D817FC0E3391041F823C30ADE11BED785AD2FDB04E32F8BAE3F34DB34B62` | 运行部署预检，或隔离提取和编译后运行完整性检查。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_guard.h` | `18AF20229DFD4E1032F415F9652CCD6AB8B6166A50CD616EDC34113E397CA303` | 定义两种译本、结构结果、字节快照和占位符接口。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_guard.cpp` | `1CFDBFE37020D2003021CE103DC6B44DA7E6AF6AF621CA93E93EC8DBC22C963D` | 验证 QM 容器、编码、去重、散列索引和应用词条参数。 |
| `apps/windows/motedeck-cpp/src/app/resources/text.h` | `95CE75D047B810A1F8BE6F5FDAB80819E6454270BB55F7DD995BD94748613C7A` | 固定上下文的 17 个英文源词及按需取词函数。 |
| `apps/windows/motedeck-cpp/translations/motedeck_zh_CN.ts` | `BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599` | 对应 v0.4.9 Chromecast 界面的简体中文译稿。 |
| `apps/windows/motedeck-cpp/tools/translations/CMakeLists.txt` | `4685A8A06171EB760FBFABE27B143FF2C7A64027D87B66F609269CAF7AFC62F1` | 仅依赖 Qt Core 的构建校验工具。 |
| `apps/windows/motedeck-cpp/tools/translations/main.cpp` | `BC18BE05B8F0A1159990778B72C19DC742127B07C3BB974422A771F92C0E68B0` | 预检、双向词条对齐、QM 逐字节比对和实际回读。 |
| `apps/windows/motedeck-cpp/tools/translations/ts_catalog.h` | `0865F59158A4BA35DBC4D92FA95390E601DDB94DE1DC55184342257AF41129B9` | 定义 TS 键、词条和错误位置。 |
| `apps/windows/motedeck-cpp/tools/translations/ts_catalog.cpp` | `2FDFA272D753349DC41773361D3C4CBF1D568E630D95CA73E537AA40253AB8D8` | 以流式 XML 检查 TS 并读取有效词条。 |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `F7BB02406E89F905FF47DBF5326F7AA904DCC1E29BAF2DD374BC096D2DF36727` | 增加资源测试、独立数据和中文部署前置。 |
| `apps/windows/motedeck-cpp/tests/resources/catalog_tests.cpp` | `BB1DE74C9309CF7DAFF51F1060C3E3A71C70EA5D514D138A1D2254A651CF5232` | 验证英文取词、中文实际 QM 及 Qt 原件的取消词条。 |
| `apps/windows/motedeck-cpp/tests/resources/catalog_expectations.tsv` | `8B8EB874AAB3AC0C55FAADA7B5BB45CED9897C7FA7B1B5C68866EA1535E12528` | 独立 UTF-8 双语期待数据。 |
| `THIRD_PARTY_NOTICES.md` | `0B72215C9ABBF3D86B134F59FBEA2074698D502B498E59A2FEE7768C6EFB4772` | 记录 LinguistTools、标准译本来源和运行分发边界。 |

实施自查使用 CMake 3.24.2、Visual Studio 2022 v143 x64、Windows SDK 10.0.26100.0 与 Qt 5.13.2 MSVC x64。构建路径特意包含空格。

| AC | 自查操作和结果 |
| --- | --- |
| AC-01、AC-03 | 对默认中文的 `.build/translation selfcheck` 执行 `cmake --build $build --config Debug --target MoteDeckWidget motedeck_resources_tests motedeck_check_translations --parallel` 后，独立核对输出 17 条有效词条。构建、检查和资源测试前后源 TS 的 SHA-256 及修改时间相同。 |
| AC-02、AC-10 | 同树的 Widget 和资源测试旁各有两份相同 QM。共享的一套文件为应用 1078 字节、Qt 标准译本 117340 字节。执行 `ctest --test-dir $build -C Debug -R '^resources[.]' --output-on-failure --no-tests=error`，`resources.Catalog.SourceAndDeployment` 通过。 |
| AC-02、AC-03、AC-10 | 在 `.build/translation en selfcheck` 以 `-DMOTEDECK_DEFAULT_LANGUAGE=en -DBUILD_TESTING=OFF` 配置。单建 Release `MoteDeckService` 后确认运行目录没有 `translations/` 子目录，再建 `motedeck_check_translations`，独立核对输出 17 条。首建沿用 004 的 `qtmain.pdb` 缺失警告，Service 链接成功。 |

独立代码审查、V0/V1 完整矩阵、集中故障测试与正式 Release 体积验收留在对应任务。

### A02-R 实施交付清单

基准仍为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`，副本为 `.build/work-008a`。A01-R 独立复审通过的 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位分别为 `08E3985841AF`、`896FF04EA586`、`7953CA76BC07`。本轮仅回填任务和交付记录，实施集合仍为原 15 份文件，其中 7 份按 AC3-1 至 AC3-3 修订。

| 仓库相对路径 | SHA-256 | 本轮变化 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/CMakeLists.txt` | `23B6087070BD633DB51614AFD33C5B0E5E6441B50D89B604BC1AFE9B83DEED39` | 同 A02。 |
| `apps/windows/motedeck-cpp/cmake/Translations.cmake` | `A750193D98E501FB10227180599E98240760B88F0F2A2EAEAC1C1546D6D48553` | 两提取目标统一调用脚本，维护目标依赖现有校验器。 |
| `apps/windows/motedeck-cpp/cmake/CheckTranslations.cmake` | `D52403F665F3B2FA9A327F94E98A52BF517B637F9F75CADB910585D37BB0A13A` | 判定两路提取诊断，隔离参考、快照与合并候选。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_guard.h` | `18AF20229DFD4E1032F415F9652CCD6AB8B6166A50CD616EDC34113E397CA303` | 同 A02。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_guard.cpp` | `5AC803586C5C5FA42015669621CEFD16FC711C1CCBFC2F4D2CD3D565A9549C56` | 识别 Qt 可消费的数字并拒绝非规范编号。 |
| `apps/windows/motedeck-cpp/src/app/resources/text.h` | `95CE75D047B810A1F8BE6F5FDAB80819E6454270BB55F7DD995BD94748613C7A` | 同 A02。 |
| `apps/windows/motedeck-cpp/translations/motedeck_zh_CN.ts` | `BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599` | 同 A02。 |
| `apps/windows/motedeck-cpp/tools/translations/CMakeLists.txt` | `4685A8A06171EB760FBFABE27B143FF2C7A64027D87B66F609269CAF7AFC62F1` | 同 A02。 |
| `apps/windows/motedeck-cpp/tools/translations/main.cpp` | `183087F39C66123D97918419E5E984E3E71754060C6ED7D2C0655B446EE92464` | 新增候选键集核对、快照冲突检测和 QSaveFile 发布。 |
| `apps/windows/motedeck-cpp/tools/translations/ts_catalog.h` | `B456E744F021758474639BA5CA1D50D6E8A2B051426ED19BB5D6F7D69A138AEC` | 提供完整 TS 字节读取和按快照解析接口。 |
| `apps/windows/motedeck-cpp/tools/translations/ts_catalog.cpp` | `6E1E0F41AD4FFE2BBACE6BC4A3D3F82994DAE7757F839919802C732EE6DCC184` | 按安全令牌遍历停用正文，拒绝有效长度变体。 |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `F7BB02406E89F905FF47DBF5326F7AA904DCC1E29BAF2DD374BC096D2DF36727` | 同 A02。 |
| `apps/windows/motedeck-cpp/tests/resources/catalog_tests.cpp` | `BAC2A40834D7E38B0C83D929511AAC6DAA0BB249417ABA1B928577CE6D7923CC` | 增加 Unicode、混合编号、合法换序及普通百分号回归。 |
| `apps/windows/motedeck-cpp/tests/resources/catalog_expectations.tsv` | `8B8EB874AAB3AC0C55FAADA7B5BB45CED9897C7FA7B1B5C68866EA1535E12528` | 同 A02。 |
| `THIRD_PARTY_NOTICES.md` | `0B72215C9ABBF3D86B134F59FBEA2074698D502B498E59A2FEE7768C6EFB4772` | 同 A02。 |

自查环境沿用 A02 的 VS 2022 v143 x64、CMake 3.24.2 和 Qt 5.13.2 MSVC x64。定向修改的夹具位于独立的 `.build/A02-R source`，构建树为 `.build/A02-R build`。

| 意见 | 实施自查结果 |
| --- | --- |
| AC3-1 | 在原中文 Debug 构建树编译资源测试和 `motedeck_check_translations`，`ctest --test-dir $build -C Debug -R '^resources[.]' --output-on-failure --no-tests=error` 两个测试均通过。副本额外含 `%０` 的译文经编译后被显式检查以占位符错误拒绝，退出码 1。恢复原稿后校验 17 条。 |
| AC3-2 | 对故意截断的生产 UI，按 A2 直接运行同版 `lupdate`。它返回 0，报告 UI XML 解析错误并写出 17 条。副本的两个目标均因提取诊断返回 1，前后 TS 的 SHA-256 与 UTC 修改时间一致。修复 UI 后两目标返回 0，再次维护无变化时保留 TS 摘要和时间。头文件、C++、UI 各添一个源词后，维护发布三条待译，合成补译后校验 20 条。 |
| AC3-3 | 副本添加含变体的 `obsolete`、`vanished` 两条历史记录后，完整性目标返回 0，仅计 17 条，QM SHA-256 未变。将现有有效词条改成同类变体结构，完整性目标以有效长度变体错误返回 1。恢复 17 条后通过。交付副本原译稿的 SHA-256 与 UTC 修改时间保持一致。 |

A03 代码复审与 A04 的隔离验证见下文。F01/F02 集中检查待执行。

### A03 复审与 A04 独立验证

代码复审由 code_review_008a 于 2026-12-27 完成，结论为 PASS。A02-R 基准为 e2f511f32e4fd6a2a5dc48b344101ff88b6f9498。复审前 spec.md、plan.md、tasks.md 的 SHA-256 前 12 位依次为 08E3985841AF、896FF04EA586、4E211F9A95B2，15 份实施文件与 A02-R 交付清单一致。A03 首轮的 AC3-1、AC3-2、AC3-3 均经独立复审。

verify_008a 于 2026-12-27 在 .build/work-008a 验证同一受审版本，隔离验证结论为 PASS。验证前后逐一核对 15 份文件 SHA-256，均与交付清单相符。CMake 与 CTest 3.24.2、Visual Studio 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0，Qt 5.13.2 MSVC x64。同一已核对 Qt 前缀的 bin 提供 lupdate、lrelease 与 lconvert。通过 MOTEDECK_GTEST_ARCHIVE 使用本地固定 GoogleTest v1.14.0 归档，SHA-256 为 8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7。以下证据路径相对隔离副本内的 .build/a04-04424e58/。

| 验收 | 检查和实际结果 |
| --- | --- |
| AC-01 | V0 普通构建、显式检查和测试前后，受审 TS 的 SHA-256 恒为 BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599，LastWriteTimeUtc 恒为 2026-12-26T21:14:16.9164232Z。中文普通构建用 lrelease 生成 QM，两份配置的 VS 任务日志均记录预检在复制前执行。普通构建路径无 lupdate 或维护目标。副本按 A2 从 src/ 独立提取的 17 个有效键与原稿逐项一致，首次运行 motedeck_update_translations 退出 0，原稿字节及时间一致。单独添加生产头文件、C++、UI 后，显式维护退出 0，仅这三项待译。补译后显式检查退出 0，核对 20 项。lconvert 从 QM 回读三条合成译文，与补译相同。证据为 fixture2-logs/ 的 raw-reference、initial-maintenance、three-additions、synthetic-translated、synthetic-QM-readback 日志。 |
| AC-02 | 未指定语言的缓存为 zh_CN，显式 en 缓存为 en。中文 Debug、Release 的 bin 与 tests 配置目录各有两份源名 QM，应用文件 1,078 字节，SHA-256 为 19E9E2E80D840060BD971E27491AB23DC88E7CD3661DBCC1FEA8A3468918D843，与生成原件一致。Qt 原件和四处副本均为 117,340 字节，SHA-256 为 6B2368BDEA3C263B8C9AB21A436FB05CBC20964FB6ED52494B536C51E8E63533。英文两配置的 bin 和 tests 均无 translations/。两个新树分别只构建 Release 的 MoteDeckWidget 或 MoteDeckService。首建及重建退出 0，另一程序未生成，部署摘要、时间和译稿保持一致。VS 项目确认生成规则唯一，属于 motedeck_qm，Widget、Service、资源测试共用预检和部署。证据为 single-widget-logs/、single-service-logs/ 和 binary-final.log。 |
| AC-03 | 两种语言、两配置均执行 cmake --build $build --config $mode --target motedeck_check_translations --verbose，四次退出 0，各报 17 条有效译文。按 A2 的同前缀工具和 -nounfinished -nocompress 重新生成的独立对照 QM 与产物字节一致。resources.Catalog.SourceAndDeployment 四次通过，核对 17 条真实英文源词，中文逐项检查上下文与译文，Open MoteDeck 和“打开MoteDeck”均符合要求。附查 Qt 原件的 QDialogButtonBox / Cancel 为“取消”。另用 BUILD_TESTING=OFF 的两个新树执行中英文 Release 构建与显式检查，四次退出 0，未获取 GoogleTest，各核对 17 条。真实按钮留 B04。 |
| AC-10 | V0 每语言运行 Debug、Release 全部构建、独立检查、发现与分组 CTest。四次发现与全量运行各 7/7，core、buttons、resources、ui 分别为 3、1、2、1，无跳过及超时。四个 Windows 原生插件下的隐藏入口在四种组合中共启动 16 次，均在 10 秒内退出 0。dumpbin /dependents 确认 Widget 直接导入 Widgets、Core，Gui 由 Widgets 引入。三后台程序仅导入 Qt Core，资源测试也只导入 Qt Core，core 和 buttons 测试无 Qt 导入。检查构建图、链接命令、英文源码、具名函数及第三方说明。校验器、GoogleTest 和开发工具不进入四程序。证据为 zh_CN-logs-rerun/、en-logs-rerun/、binary-final/ 和终端二次复核。 |
| AC-10 体积 | 从 e2f511f 的干净源码归档用同工具链与测试开关构建 Release，基准 5/5。基准与中英文的 Widget、Service、Receiver、Watchdog 逐份均为 20,480、14,848、14,336、14,336 字节。中文只新增共享 QM 1,078 + 117,340 = 118,418 字节，英文新增 0 字节。四个 Release 程序各生成同名 PDB，PDB 与测试、构建工具不计入运行增量。两语言仍出现 Qt 启动库 qtmain.pdb 缺少调试信息的 LNK4099，与基准一致。证据为 base-logs/、binary-final/Release-bytes.csv 与两配置构建日志。 |

| V1-R | 独立复现与结果 |
| --- | --- |
| AC3-1 | 通过 CTest 运行 resources.Catalog.PlaceholderSyntax，四种组合均通过。按 Unicode 码位核对五种全角和混合形式及 ASCII 的 %0、%01、%100，普通百分号、双百分号和合法顺序调整的期待值均通过。副本的 Open %1 译文保留 %1 并加 %０，编译产物和新编对照 QM 的 SHA-256 相同，均为 5416722A21716DDDD8002FFDD1A6DBB4F6E1B9AB86A4494B7BC9BA738E679BB4。motedeck_check_translations 以参数错误退出 1。恢复后退出 0，回到 17 条，再跑双语言双配置的资源用例均为 2/2。 |
| AC3-2 | 副本新增无可译文本的截断 UI。同前缀原始 lupdate 按 A2 向空路径提取，退出 0，stdout 为空，stderr 报第 1 行第 104 列的 XML 意外结束，仍写出原 17 键。两目标明确因源提取诊断退出 1。分别核对该副本原稿的 SHA-256 为 BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599，UTC 修改时间为 2026-12-26T21:48:48.9815457Z，每次前后均一致。修复 UI 后两目标退出 0，原稿摘要及时间仍相同，再验证三来源新增及补译。 |
| AC3-3 | 在副本 TS 同一上下文插入两条分别含 obsolete、vanished 的历史长度变体，显式检查退出 0、只计 17 条，QM 摘要与基线一致。单独将当前 Open %1 的正文改为长度变体，原上下文和键保留，显式检查以有效长度变体错误退出 1。恢复原稿后退出 0，再次计 17 条。 |

V1-R 详细日志见 fixture2-logs/，双语言资源复跑见 isolated-regression/。源码和工具变体均位于独立副本，受审实现与 Qt 安装均按验证前版本保留。git diff --check 以及 15 份文件的尾部空白和文件尾换行检查通过。主工作区同步、同版复核及集成回归另见下方记录。F01/F02 集中异常、B/C、真实托盘和桌面对照、实机、实际发布材料和干净机验证仍待各自任务。

### A 主工作区同步复核清单

2026-12-27，`implement_008a` 将 A 的已审增量同步到主工作区 `feature/client-architecture`，基准 `710c92a086bdd221631f8d99774fff7a04a2a2ea`。来源为 `.build/work-008a` 的 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`，A03 复审与 A04 通过的 15 项实施摘要见 A02-R 清单。源副本三份规格文件的 SHA-256 前 12 位依次为 `08E3985841AF`、`896FF04EA586`、`36CF8C001AD4`。主工作区 `spec.md`、`plan.md` 与其逐字节一致，本页补录同步状态和清单。

下表是主工作区获独立复核的版本。13 项与 A04 验证版本逐字节相同。另两项在主仓已有的测试接线和第三方说明上叠加 A 的改动。

| 仓库相对路径 | 主工作区 SHA-256 | 相对 A04 验证版本 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/CMakeLists.txt` | `23B6087070BD633DB51614AFD33C5B0E5E6441B50D89B604BC1AFE9B83DEED39` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/cmake/Translations.cmake` | `A750193D98E501FB10227180599E98240760B88F0F2A2EAEAC1C1546D6D48553` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/cmake/CheckTranslations.cmake` | `D52403F665F3B2FA9A327F94E98A52BF517B637F9F75CADB910585D37BB0A13A` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_guard.h` | `18AF20229DFD4E1032F415F9652CCD6AB8B6166A50CD616EDC34113E397CA303` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_guard.cpp` | `5AC803586C5C5FA42015669621CEFD16FC711C1CCBFC2F4D2CD3D565A9549C56` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/src/app/resources/text.h` | `95CE75D047B810A1F8BE6F5FDAB80819E6454270BB55F7DD995BD94748613C7A` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/translations/motedeck_zh_CN.ts` | `BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/tools/translations/CMakeLists.txt` | `4685A8A06171EB760FBFABE27B143FF2C7A64027D87B66F609269CAF7AFC62F1` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/tools/translations/main.cpp` | `183087F39C66123D97918419E5E984E3E71754060C6ED7D2C0655B446EE92464` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/tools/translations/ts_catalog.h` | `B456E744F021758474639BA5CA1D50D6E8A2B051426ED19BB5D6F7D69A138AEC` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/tools/translations/ts_catalog.cpp` | `6E1E0F41AD4FFE2BBACE6BC4A3D3F82994DAE7757F839919802C732EE6DCC184` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `D29CD0F8EFDBD60D18B83612E9D7675C34256F3CD5CF29D0957ACB7F5D85E870` | 接入 A 的原资源测试定义，保留 005 日志、006 IPC 及 007 配置测试接线。 |
| `apps/windows/motedeck-cpp/tests/resources/catalog_tests.cpp` | `BAC2A40834D7E38B0C83D929511AAC6DAA0BB249417ABA1B928577CE6D7923CC` | 逐字节一致。 |
| `apps/windows/motedeck-cpp/tests/resources/catalog_expectations.tsv` | `8B8EB874AAB3AC0C55FAADA7B5BB45CED9897C7FA7B1B5C68866EA1535E12528` | 逐字节一致。 |
| `THIRD_PARTY_NOTICES.md` | `0EAE988A112AD07DF73F57E9D6FDB50A0B45E18DC5101697F5D1162B434261B7` | 接入 A 的 Qt 翻译许可说明，保留 007 的 Unicode Character Database 15.0.0 说明。 |

`code_review_008a` 独立复核上述 15 项及两个共享文件的累计增量，结论为 `PASS`。主工作区复核时本页 SHA-256 前 12 位为 `BF938B965742`，`spec.md` 和 `plan.md` 分别为 `08E3985841AF`、`896FF04EA586`。

### A04 · 主工作区正式集成回归

`verify_008a` 于 2026-12-27 对 `feature/client-architecture` 基准 `710c92a086bdd221631f8d99774fff7a04a2a2ea` 上的同步版复核并执行 V0、V1 和 V1-R，结论为 `PASS`。15 项实施文件的 SHA-256 在构建前后均匹配主工作区复核清单。13 项与隔离版逐字节一致，另两项保留 005–007 的累计接线和许可说明。实际日志、发现列表、VS 项目和依赖证据位于 `.build/a04-main-6307d1b4/`。

验证环境为 Windows x64、Visual Studio 2022 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、CMake/CTest 3.24.2 和 Qt 5.13.2 MSVC x64。Core、Gui、Widgets 双配置链接探针通过，LinguistTools 的三个工具来自同一核对过的 Qt 前缀。GoogleTest v1.14.0 使用固定的本地归档，SHA-256 为 `8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7`。

| 验收 | 执行与结果 |
| --- | --- |
| AC-01 · V0、V1 | 普通构建、显式检查、CTest 与单目标重建前后，主 TS 的 SHA-256 均为 `BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599`，`LastWriteTimeUtc` 为 `2026-12-26T22:41:07.7357243Z`。普通构建日志及 VS 目标确认无提取和维护，中文两配置均先预检再复制。带空格的独立源码副本用 A2 的同前缀 `lupdate` 提取 17 个键，与原稿逐项一致。显式维护同一词表两次均退出 0，原稿字节与时间一致。分别加入头文件、C++ 和 UI 后，维护退出 0，仅新增三条待译。补译后显式检查通过 20 条，`lconvert` 从 QM 回读三条合成译文，与补译一致。证据见 `fixture-summary.log` 和 `fixture2-logs/`。 |
| AC-02 · V0、V1 | 默认树缓存为 `zh_CN`。中文 Debug、Release 在 `bin/<配置>/translations`、`tests/<配置>/translations` 共四处部署应用与 Qt 两份译本，无重复配置子目录。应用 1,078 字节，SHA-256 `19E9E2E80D840060BD971E27491AB23DC88E7CD3661DBCC1FEA8A3468918D843`，与构建产物一致。Qt 原件和四处副本均为 117,340 字节，SHA-256 `6B2368BDEA3C263B8C9AB21A436FB05CBC20964FB6ED52494B536C51E8E63533`。独立指定 `en` 的两套运行目录和测试目录均无译本。两棵新中文树各单建 Release 的 `MoteDeckWidget` 或 `MoteDeckService`，首建和重建均退出 0，另一程序未构建，部署内容、时间及源稿一致。生成规则唯一，由 `motedeck_qm` 持有。证据见两个 `single-*-summary.log`、VS 项目和 `binary-final.log`。 |
| AC-03 · V1、V1-R | 四种语言和配置组合的 `cmake --build $build --config $mode --target motedeck_check_translations --verbose` 均退出 0，各核对 17 条。独立使用同版 `lrelease -nounfinished -nocompress` 编译的对照 QM 与生成件字节一致。`Catalog.SourceAndDeployment` 四次通过，验证英文源词、中文应用词及原件 `QDialogButtonBox / Cancel`。实际按钮留 B04。对关闭测试的两语言新树做 Release 全量构建和显式校验，四次均退出 0，校验各 17 条，未获取 GoogleTest。证据见 `zh_CN-logs/`、`en-logs/`、`closed-*-logs/`。 |
| AC-10 · V0 | 中英文各以新树配置，Debug、Release 执行 `cmake --build $build --config $mode --parallel 3 --verbose`、`ctest -N`、`ctest -R "^$group[.]" --output-on-failure --no-tests=error` 和全量 CTest。四种组合各发现并通过 95/95，无跳过、失败或超时。组别为 core 23（含 IPC 20）、buttons 1、resources 2、ui 1、diagnostics 22、config 46，分组均通过。四个入口在原生 Windows 插件下按 004 清单 C 各组合均在 10 秒内退出 0，共 16 次。`dumpbin /dependents` 确认 Widget 直接导入 Widgets 和 Core，Gui 由 Widgets 引入，三个后台角色仅导入 Qt Core。资源测试仅导入 Qt Core，core 和 buttons 测试无 Qt 导入。测试、校验器和开发工具未进入四程序链接。证据见 `zh_CN-logs/`、`en-logs/`、`binary-final/`。 |
| AC-10 · Release 对照 | 用 `710c92a` 干净源码归档与相同工具链、选项构建 Release，基准全量 93/93。基准和中英文的 Widget、Service、Receiver、Watchdog 均为 20,480、14,848、14,336、14,336 字节，四个程序的 DLL 导入列表与基准一致。四份同名 Release PDB 均生成。两语言均有基准已出现的 Qt 启动库 `qtmain.pdb` 的 `LNK4099`。中文运行文件增量仅为共享的两份 QM，共 118,418 字节，英文增量为 0。证据见 `base-logs/`、`binary-final/Release-bytes.csv` 和依赖日志。 |

| V1-R | 主工作区同步版回归 |
| --- | --- |
| AC3-1 | `resources.Catalog.PlaceholderSyntax` 四种组合均通过。合成译文保留 `%1` 并追加 `%０`，产物和独立对照 QM 的 SHA-256 均为 `5416722A21716DDDD8002FFDD1A6DBB4F6E1B9AB86A4494B7BC9BA738E679BB4`。显式检查因占位符错误退出 1，恢复后退出 0，计 17 条。 |
| AC3-2 | 截断合成 UI 时，直接调用同版 `lupdate` 退出 0，stdout 为空，stderr 报 XML 第 1 行第 104 列意外结束，仍输出 17 个键。显式检查和维护均因提取诊断退出 1。两次前后副本 TS 的 SHA-256 均为 `BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599`，UTC 修改时间均为 `2026-12-26T22:44:03.7480156Z`。修复 UI 后两个目标均退出 0，原稿字节和时间一致。 |
| AC3-3 | 往副本加入同时带长度变体的 `obsolete`、`vanished` 消息，检查退出 0，计 17 条，生成 QM 的摘要仍与基线一致。单独将现有有效译文改成相同长度变体结构后，校验以有效长度变体错误退出 1。恢复后退出 0，计 17 条。 |

`git diff --check`、实施文件末尾空白检查及源码目录生成物检查通过。异常和新增词均在独立合成副本完成。F01/F02 等集中异常、B/C、真实托盘、桌面对照、正式发布材料、干净机及硬件实测仍待各任务执行。
