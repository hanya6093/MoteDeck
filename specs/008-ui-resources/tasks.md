# 008 · 界面资源任务与验收记录

对应[规格](spec.md)和[方案](plan.md)。承接 [002 T04a](../002-client-architecture/tasks.md) 与 [001 T03–T05](../001-client-conventions/tasks.md)。编号只属本清单。首轮 A、B、C 均为 `CHANGES_REQUIRED`。第二轮 A 方案通过独立复审后，A02 交付的首版代码在 A03 收到 `CHANGES_REQUIRED`。本轮 A01-R 已通过独立方案复审，A02-R 已交付。A03 复审与 A04 独立验证已在隔离副本通过，主仓同步与集成回归已通过，见本页正式集成记录。原 A01、A02 勾选保留为历史进度。 已验 A 记录不变。B01、B02 的勾选仅表示首版完成。B03 首轮为 `CHANGES_REQUIRED`，K、P 修订及其合版已通过 B03 复审和 B04 隔离验证。合入共用入口另按 X。

## 分工与版本

按 [002 独立审查顺序](../002-client-architecture/plan.md)分配。主代理只调度和管理。每一项分别由五个不同岗位承担，原始设计和独立方案审查各用一位 `gpt-6.3-astra xhigh`，实施、全新独立代码审查、另一位独立验证各用一位不同的 `gpt-6.2-sol xhigh`。全部默认速度，不启用 1.5 倍。不得自批、兼任或把实施者自查写成独立验收。

- A、B、C 均有专属 AC、改动范围、方案审查、代码审查和验证。可以提前分别审查三项设计。每项只有本版方案 `PASS`、直接前置已独立验证才可实施，只有本版代码 `PASS` 才能开始该项独立验证。已审版本变化时回到受影响的最早环节，后续结论不得继承。
- 三份设计文档与实现分开提交。A、B、C 的实现分别独立提交，每项包含自己的测试和必要构建接线，均须可单独验收。A 不依赖 B、C，B 不依赖 C。后项不得提前修改前项的待审文件。交接时列出提交号，或基准提交及本项全部新增和修改文件的相对路径、逐文件 SHA-256 及内容摘要。共享文件按本次前后版本说明差异，验证者核对同版再执行。只追加记录不改变已审技术范围。未获提交授权时仍分别交付文档、A、B、C 的独立清单，不执行提交。
- 每轮记录人员、日期、版本、问题、证据及修订。审查结论仅用 `PASS`、`CHANGES_REQUIRED`、`BLOCKED`。需修改时补复现、AC、方案与任务，独立复审后再改代码并重验，记录受影响的正常回归。阻塞时列解除条件，其他独立任务可继续。不得以本项一处通过代替另一项、真实集成或第二阶段结论。

## 第一阶段 · 三个资源交付和共用入口接线

下列路径相对 `apps/windows/motedeck-cpp/`，根目录文件另注。实施项的验证方法供交付核对及下一轮执行，实际独立验证只由各 04 项承担。

### A · 001 T03 翻译工具与词条

- [x] A01 · AC-01、AC-02、AC-03、AC-10 · 前置为三份文档及 [004 工程契约](../004-build-skeleton/plan.md)。独立审查规格 A、方案 A/D、下方 V0/V1/V4 和 A 的修改清单。对照旧文本及本机 Qt 工具，核对受控前缀、提取范围、单一生成者、部署、非回写和许可边界。输出本版 A 审查意见与证据，只有 `PASS` 才交 A02。
- [x] A02 · AC-01、AC-02、AC-03、AC-10 · 依赖 A01 和 [004 T07](../004-build-skeleton/tasks.md)。修改客户端 `CMakeLists.txt`、`cmake/Translations.cmake`、`src/app/resources/text.h` 及同目录 `catalog_guard.h/.cpp`、`translations/`、`tools/translations/`、`tests/CMakeLists.txt`、`tests/resources/` 和根 `THIRD_PARTY_NOTICES.md`。交付构建选项、词表、显式提取、QM 部署前结构检查、单一部署规则、全新对照编译与校验器、独立期待表和 `resources.` 测试。逐目标核对 V1 的依赖及输出，确认无 B/C 接线、普通目标写 TS 或测试工具进入运行包，提交本版清单待审。
- [x] A01-R · AC-01、AC-03、AC-05 · 前置为首版 A03 意见和本轮三份文档。独立复审方案 A2–A4、B2 与本页 V1-R、F01/F02，逐项核对下表 AC3-1 至 AC3-3 以及空白夹具的处置。记录本轮版本、意见及边界，只有本版方案 `PASS` 后才可启动修订实施。
- [x] A02-R · AC-01、AC-03、AC-10 · 依赖 A01-R。仅在原 A02 的 15 项清单内修改必要文件。使用现有 `cmake/Translations.cmake`、`cmake/CheckTranslations.cmake`、`tools/translations/`、`src/app/resources/catalog_guard.*` 和 `tests/resources/`，交付共用提取判定、维护原子写入、停用项处理和占位符回归。按 V1-R 复核三项差异，保留原 17 条词表与全部初版摘要，另列本轮全部文件及变化，仍不接入 B/C。
- [x] A03 · AC-01、AC-02、AC-03、AC-10 · 首轮依赖 A02，复审依赖 A02-R。全新 Sol 独立审查 A02 全部文件、Windows 多配置与单目标构建、校验失败出口、测试期待值及 V4 防护。复审逐条核对方案 A、V1-R 和首轮意见，记录结论和版本，当前代码 `PASS` 才交 A04。
- [x] A04 · AC-01、AC-02、AC-03、AC-10 · 依赖 A03。另一位 Sol 在本版执行 V0、V1 和 V1-R，核对无 B/C 也能构建、校验、独立运行测试。回填 A 审查和四条 AC 证据。两语言双配置通过且范围可单独提交才交 B02，集中异常留 V4。

### B · 001 T04 Widget 与 Service 语言加载

- [x] B01 · AC-04、AC-05、AC-09、AC-10 · 前置为三份文档、A 的词条和部署契约。独立审查规格 B、方案 B/D、V0/V2/V4。核对角色、首个消费者、线程、早停、译者与字节所有权、005 结果映射及 004/后续入口的接合点。记录独立意见，当前设计 `PASS` 才交 B02。
- [x] B02 · AC-04、AC-05、AC-09、AC-10 · 依赖 B01、A04。修改 `src/CMakeLists.txt`、`src/app/resources/`、`src/app/widget_main.cpp` 和 `service_main.cpp`、`tests/CMakeLists.txt`、`tests/resources/` 及 UI 测试源。交付 A4 运行守卫、读取和任务启动接口、可替换的安装注册器、标准按钮上下文适配、会话与结果、受限观察者、两入口顺序、Core 与离屏测试。以 V2 检查先装译者后取词、英文不读盘、逆序销毁及异常出口。保留 A 的可用性、004 隐藏窗口及已接入的入口生命周期，交付独立清单。
- [x] B01-R · AC-04、AC-05、AC-09、AC-10 · 前置为 B03 首轮意见与本轮三份文档。独立审查 B1–B4、D、V2-R、F02。K 逐项核对省略注释、双向缺键、同文歧义、生成依赖和 A 不变边界。P 核对 Windows 本地与 UNC 路径、错误分类和测试进程。分别记录 K、P 同版结论，只有对应方案 `PASS` 才交实施，X 另审。
- [x] B02-RK · AC-05、AC-09、AC-10 · 依赖 B01-R 的 K 通过和首版 B02。在 `src/CMakeLists.txt`、新增 `tools/translations/catalog_keys.cpp`、`src/app/resources/` 的应用索引、加载器和会话、`tests/CMakeLists.txt` 及 `tests/resources/` 内交付 B3 键表生成、工作线程匹配、安装前交接、精确查询和 V2-R K 用例。复用 A 已验接口，不能修改 A 源文件、工具目标或部署协议。交付相对 B02 的独立清单、构建图和自查，原词条与合成夹具分列。
- [x] B02-RP · AC-04、AC-05、AC-09、AC-10 · 依赖 B01-R 的 P 通过和首版 B02。在 `src/app/resources/catalog_source.cpp` 及其内部路径辅助、`tests/resources/` 和必要的测试接线内交付 B4 路径转换、真实精确读取和 V2-R P 用例。不得改为可指定目录的生产接口。与 K 串行维护共享清单，交付独立增量与自查。
- [x] B03 · AC-04、AC-05、AC-09、AC-10 · 首轮依赖 B02。复审分别依赖 B02-RK、B02-RP。全新 Sol 依次独立审查两个可单独提交的修订及其合版，附逐项摘要、K/P 结论和 B02 全量意见。按 B1–B4、D、V2/V2-R/F02 核对无界面线程等待读盘、无缺省键冒领、无路径回退、旧通知失效、无日志自由字段、无 Service GUI 链接及 A 不变。只有相应代码 `PASS` 才交独立验证。
- [x] B04 · AC-04、AC-05、AC-09、AC-10 · 依赖 B03 对应版本通过。另一位 Sol 分别验收 K、P 的 V2-R，合版执行 V0、V1 回归、V2、V2-R。记录两种入口、Core 菜单取词、离屏与诊断、构建图、部署文件和 Release 增量。复核实际版本与 K、P 独立清单，只有两项及合版均通过才交 C02 与 X02。完整共享入口、实际托盘和真实日志仍各自待验。

### C · 001 T05 共享 QSS 与三种外观

以下勾选均指隔离副本的原 C 交付。主工作区接线的同版代码审查与独立验收另按本页记录。

- [x] C01 · AC-06、AC-07、AC-08、AC-09、AC-10 · 前置为三份文档及 A、B 的资源和入口契约。独立审查规格 C、方案 C/D、V0/V3/V4，逐项对照 Tokens、旧控件与测试。核对静态资源链接、系统色来源、切换与保留旧样式、禁用反馈及下游页面边界。记录独立意见，当前设计 `PASS` 才交 C02。
- [x] C02 · AC-06、AC-07、AC-08、AC-09、AC-10 · 依赖 C01、B04。修改客户端和 `src/CMakeLists.txt`、资源编译所需 `cmake/`、`resources/motedeck_styles.qrc`、`resources/styles/`、`src/ui/`、`src/app/widget_main.cpp`、`tests/CMakeLists.txt` 和 UI 测试源。交付应用参数隔离、静态资源注册、受控读取、主题控制器、实例提示色、字体与控件状态及独立入口和离屏夹具。按 V3 对照各类控件及禁用状态，核对入口不增加产品样例和真实配置读写，提交独立版本清单。
- [x] C01-R · AC-06、AC-07、AC-08、AC-09、AC-10 · 前置为 C03 首轮三组意见及当前三份设计文档。独立复审 C3.1 普通下拉、C3.2 按钮、V3 两用途与状态矩阵，以及 C1、C2 失败回退和依赖边界。对照原 QML、FluentWinUI3 和 Qt 5.13.2 的实际行为，逐组记录同版意见和结论。仅相应设计 `PASS` 后可修改。
- [x] C02-R1 · AC-07、AC-08、AC-10 · 依赖 C02 与 C01-R 下拉项通过。修改 `src/ui/`、`src/CMakeLists.txt`、三份共享 QSS 和 UI 测试及必要测试接线。交付 C3.1 统一下拉、列表委托、弹出几何、箭头和 V3 下拉回归。以 V3.1 核对多选项定位、滚动、浏览、提交、取消、禁用、形状及首次样式失败。清单列明相对首版的文件和测试证据，不增加运行依赖。
- [x] C02-R2 · AC-06、AC-07、AC-08、AC-10 · 依赖 C02 与 C01-R 按钮项通过。在 `src/ui/`、三份 QSS、UI 测试和必要的目标接线中交付 C3.2 的用途字重、键盘外环与安全清理。以 V3.2 核对正常内色、边线、环、按下、换肤、几何和焦点切换。独立列出改动及证据，保留已有输入框、导航与下拉状态。
- [x] C02-R3 · AC-06、AC-07、AC-09、AC-10 · 依赖 C01-R 验证项通过及前两项交付的控件接口。仅修改 `tests/theme_tests.cpp`、必要的 UI 测试辅助、独立测试数据和 `tests/CMakeLists.txt`。按 V3.3 交付共同主夹具与独立弹窗、真实交互、状态保存与逐格证据。发现其他生产偏差先回对应规格和实现项，不能降低预期让测试通过。
- [x] C03 · AC-06、AC-07、AC-08、AC-09、AC-10 · 首轮依赖 C02。复审逐项依赖 C02-R1、R2、R3，合版依赖三项交付。全新 Sol 按清单独立复核 C 全部改动及双配置接线，核对首轮三组问题、QSS 和辅助控件边界、几何与交互、真实渲染、旧行为依据、默认回退、通知及无额外依赖。分别记录三项与合版结论。只有相应代码 `PASS` 才交 C04。
- [x] C04 · AC-06、AC-07、AC-08、AC-09、AC-10 · 依赖 C03 对应版本通过。另一位 Sol 核对版本并独立执行对应 V3.1–V3.3，合版在新树执行 V0、V1、V2 回归和完整 V3。保留中英文、跟随两种实际底色、固定浅深、两用途和双配置的独立结果。三项和合版通过且各增量可单独提交后，向 002 T04a 和 001 T03–T05 交回已验范围。X、F03、I01–I03 仍由各自任务验收。

C02-R1 至 R3 在同一副本串行维护共享文件。每项分别交付前后 SHA-256、独立可构建增量、定向自查命令和结果。最后交付合版清单及双语言双配置全量自查。共同文件按实际叠加顺序注明上一步摘要，测试与相应改动一起交审，设计单独交付。禁止把首版 C02 的自查继承为修订版验证。

### X · 与 009 A 共用入口，独立于 B04 的合入验收

主仓按 007 → 008 A → 009 A 集成。B04 基于独立 004 副本。下列编号与 009 的同号 X 任务对应同一交付清单和同一组证据，不能重复实现。X 的设计与代码、B 两项修订及 X 的接线实现分别交付和提交。集成树保留 009 A 的入口历史，不能将只适用于 004 的两个 B 入口直接并到主仓。

- [x] X01 · AC-11 · 首轮双方均为 `CHANGES_REQUIRED`。复审前置为 008、009 修订后的三份文档和 008 B、009 A 的对应接口清单。双方对同版 X、VX 分别独立审查，逐条核对本页 X-R1 至 X-R3、009 第 5、7 节及其 VX。留存两侧版本、审查结论和未决差异。两边同版均 `PASS` 才算本项通过。
- [x] X02 · AC-11 · 依赖 X01、008 B04 和 009 A 的 T05 均通过。在含 009 A 的隔离树保留 B 已审的库及测试，串行适配共用的 CMake、`src/app/`、`src/app/process/` 和入口测试。交付 X 的 `CatalogLoader` 适配、共享入口就绪与停止接线、真实回收和 VX 双配置夹具。清单逐项区分原样继承、004 专用入口未采用部分和本次接线。不得改 A 的部署契约、005 的事件目录或引入 C 的实现。以本页和 009 的 VX 在独立树自查两语言各 Debug、Release，运行显式翻译检查、三项进程用例和全量 CTest。逐项附发现数、顺序与异常退出证据、四角色部署及导入、Release 体积、文件摘要与共享文件差异。核对交付版本与两侧前置相符、无跳过或未解决失败、能独立提交才送 X03。自查与独立验证分开记录。
- [x] X03 · AC-11 · 依赖 X02。全新 Sol 以同一版本独立审查两侧接线、完整构建图、正式与隔离目标、正常与早停下真实 future 的最终持有者及所有失败出口。逐项复核 X-R1 至 X-R3、VX 的可控次序和退出码，确认隔离工厂不进入正式程序，记录 X02 文件摘要和两侧 AC 对照。只有 `PASS` 才交 X04。
- [x] X04 · AC-11 · 依赖 X03。另一位 Sol 复核同一 X02 清单，在新树独立执行本页 VX 及 009 同版加强后的 VX 全部步骤。核对两侧 X01 处置，记录每项实际命令、按序事件、终态、退出码和失败原因。双语言各 Debug、Release 全量、入口生命周期和回收证据均通过，双方清单均有记录后方可合入。差异退回对应设计或代码审查，不以任一方原验证替代。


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

### V2-R · B03 首轮两项定向回归

以下用例是第一阶段 B04 的必验项。每项单独记录前后版本、命令、退出结果和两语言双配置的断言，故障扩展留 F02。测试不得更改用户目录、已验的 A、Qt 安装或真实生产译稿。

**K · AC-05、AC-09、AC-10，消歧键。**

1. 在 `tests/resources/` 使用独立英文键和合成译文 TS、独立期待表。通过 P 的 `lrelease -nounfinished -nocompress` 为完整和逐项省略的 TS 生成不同的应用 QM。用 B3 工具从**完整**的夹具 TS 生成测试键表，运行部分 QM 时仍须用该表，不能从删减稿重新推断生产键。测试目标和生成物只在 `BUILD_TESTING` 下、与产品和部署目录隔离。对所有夹具先过 A4。用空注释和非空注释的实际记录及未保护的 Qt 查询留存首版误命中证据。
2. `resources.TranslationSession.ExactKeys` 在应用线程通过真实注册器、会话和 `QCoreApplication::translate` 取值。测试入口通过已有加载器接口交付按生产索引构造函数、已验快照及上述完整测试表建立的结果，无生产替身开关。同组 `MoteDeckTray / Open %1` 含真实空注释和 `tray-action`，两条译文应明显不同。完整时分别正确代入产品名，`nullptr` 与空串等价，未知注释只得 `Open MoteDeck`。仅漏 `tray-action` 时该项必须英文，缺省仍中文。仅漏缺省项重编后检查物理注释确被省略，缺省查询为英文，仍存在的带注释项为正确中文。每例另查 `Quit completely` 保持可用，验证停止后均回英文。英文构建同例无加载、全英文。
3. `resources.TranslationSession.StrippedComment` 另建没有默认项的组，分别只含一个和含两个不同非空注释，源码顺序与字典序相反。完整、仅删第一条、仅删第二条分别编译，实际检查省略位置。完整组即使两条译文相同也能按键命中。删减后若有两个原键可对应完全相同的物理空记录，该条拒绝猜测并记 `InstalledWithGaps / BadEntry`。另测相同译文但物理注释明确的兄弟项仍可用。正常缺键只返回英文，不冒充文件损坏。保留 V2 的真实标准按钮检查。
4. 另用 V1 第 4 项的独立源码副本，将带消歧的测试词和对应英文可提取调用加入副本，按 A 流程显式维护、补译和检查。用该副本的正式键表、真实加载器及测试调用验证完整和仅删除带注释项的部署副本，缺键不借用缺省译文。只改消歧译稿确认表更新并重链，再改无消歧的普通译文确认部署更新而表字节和时间不变。双配置、只建 Widget 或 Service 各自核对单一生成规则，在副本单独构建中文翻译库时将 TS 破坏为不闭合 XML，确认键表生成失败，不能编译链接成功或采用旧表，随后恢复并重建。受审原件的 17 条、TS 字节、时间和原有 A 检查均保持。正式关闭测试矩阵归 I03。

**P · AC-04、AC-05、AC-09、AC-10，真实长目录。**

1. `resources.TranslationSession.DeployedPath` 逐字比较盘符、UNC、两种已有扩展前缀的目录与两个固定文件名拼接结果。覆盖卷根、共享根、空格、非 ASCII、混合分隔符、短目录和两个文件在长度阈值两侧的情形。非法目录不得从工作目录补全。UNC 拼接是纯路径验证，不访问共享。
2. `resources.TranslationSession.LongDirectory` 在临时目录生成包含空格和非 ASCII 的多级本地绝对目录，按 UTF-16 代码单元计长，确保短名测试程序路径小于 260、两个实际 QM 路径各自至少 260，所有分量合法。复制本配置资源测试程序为 `b.exe` 及中文的两份已部署 QM，英文不放译本。不同工作目录放同名无效诱饵。由有界子进程仅运行 `--gtest_filter=TranslationSession.DeployedPair`，核对真正执行一个测试并正常退出，不递归启动父测试。保留实际路径长度、配置和净化后的运行证据。
3. `resources.TranslationSession.DeployedPair` 在该进程用无参生产工厂、真实异步加载器和注册器验证两个 ID。用 Widget 角色核对中文两项 `Installed` 和原应用、标准词取值，卸载后用 Service 角色核对仅应用中文。英文两轮均零读取。该用例也能在普通 CTest 目录独立通过，不依赖父进程专用开关、父目录的期待表或 GUI。标准按钮实际渲染仍按 V2 验证。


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

#### V3.1  普通下拉、箭头与多项操作

用 `ui.Theme.ComboPopup` 和 `ui.Theme.SharedControls`，按 C3.1 对照 `SelectionComboBox.qml`、`SvgIcon.qml`、FluentWinUI3 的 `ComboBox.qml` 与 `Config.qml`。下列检查使用生产通用控件和真实显示的列表。

1. 收起时核对 30 高、13 像素常规字、文字区两端实际留白 10 和 34。选用宽度接近可用文字区的合成短词，防止右端重复扣减。裁出距右 10 的 16 × 16 箭头区，与独立参考折线路径和底色比较。记录两个高端点、中央低点、两臂及中上部开口，检查开口底色、无实心填充且无第二枚原生箭头。圆端、笔宽和字形边缘以法线方向最多 1 个物理像素的抗锯齿过渡核对，不对整块放宽纯色容差。用闭合、展开、悬停、焦点、禁用状态的实际裁片确认方向和主题色，不能只数非底色像素。
2. 以 3 项和超出窗口可视高度的多项模型分别展开。选项用短文本、字面 `&` 及可区分的合成编号。确认 `SH_ComboBox_Popup` 为假并实测普通列表几何。在空间足够处和靠近上下界处，记录窗口客户区、面板、视口、首中末行与文字区。以 C3.1 独立计算位置和高度，最终坐标允许取整差 1 逻辑像素。切换当前项再开时面板不能随当前行号漂移。逐行核对 28 高、左右 7、字号 12、已提交项字重和浏览行底色。以实际文本绘制区域或无额外缩进的独立文字参考裁片核对，不仅查看委托返回值。
3. 用滚轮、方向键和竖向滚动条检查长列表能到首尾，越界行不出视口，无水平滚动。另在客户区高度足够的主夹具中用 12 个短项核对默认可见数不被 Qt 截为十项。再对空间充足的多项列表显式设 `maxVisibleItems=4`，核对四行可视且能滚动。记录切换前后选项位置、滚动范围和当前项。普通列表不预留推荐、勾号或菜单图标位。
4. 按旧测试从距右 8 的区域点击打开，鼠标移到其他有效行，投递 Home、Down、End，记录每步浏览行、原提交项和渲染。打开后事件发给当前列表或其视口，走 Qt 正常快捷键与按键路径。先 Esc 取消，再开并用 Return 确认不同项。另测空格打开、鼠标点选、外部点击取消、收起方向键改项、禁用行和禁用整框、空模型。分别计 `activated(int)` 与 `currentIndexChanged(int)`，浏览或取消均为 0，确认不同项各增加 1。检查关闭、焦点、重开初始项、关闭后不残留弹层。不得只调 `showPopup()/hidePopup()` 或直接改索引代替操作。首次样式失败时核对仍走默认路径，恢复后再开正确。

#### V3.2  按钮字重和键盘焦点环

用 `ui.Theme.ButtonFocus` 和 `ui.Theme.InteractionAndDisabledVoice`。无用途、`outlined`、`flat`、`primary`、`inverse` 分别测正常、禁用和键盘状态。记录控件请求字体的像素大小和 `QFont::Weight`，按 C3.2 核对。分别记录 `QFontInfo` 的实际字体、字重及可用字形，平台替补与请求值分开核对。宽度检查使用实际字体，不能以样式表数字代替。

1. 移走鼠标并确认离开，先取正常基线，通过 Tab 和反向 Tab 取得焦点。用宿主渲染连同按钮外至少 4 个逻辑像素一起比对。核对四边外扩 3、1 像素强调色环、中间 2 像素原底、圆角及内部原色与描边。记录聚焦前后布局槽位、外框、文字边界和邻居位置，均无位移。不得仅取按钮自身截图或检查 `mdKeyboardFocus`。
2. 测键盘焦点叠加悬停、移开、空格按下和释放，再测鼠标按下与抬起。按 C3 比对填色、焦点环存留或消失及动作次数，不能把键盘焦点当悬停。切换主题后同一可见焦点外环更新颜色。跨控件与跨窗口转焦、移动、隐藏、禁用、销毁时无旧环和焦点劫持。首次加载失败不出现自定义环，恢复后生效。

#### V3.3  主夹具与弹窗的状态矩阵

`ui.Theme.SharedControls`、`ui.Theme.InteractionAndDisabledVoice` 与 V3.1、V3.2 合用以下矩阵。可拆成受 CTest 单独发现的用例，以实际名称记录覆盖关系。用布局管理器构造一个测试专属主窗口和另一个有独立窗口句柄的 `QDialog`，各含 C3 相同用途的控件，并在同一 DPI、可比尺寸和背景下依次激活。两个窗口用不同实例，弹窗在样式生效后创建。一个对话框或只含提示色的后建窗口不能同时证明两种用途。

- 每种语言、每个配置在两个窗口分别跑四组。先请求 0，按 `SystemAndOverrides` 的真实信号路径依次送入亮、暗的活动窗口色。每次保持 `requestedMode == 0` 完成渲染和操作并留证，再进入下一组。随后分别请求 1、2，输入相反的系统色仍保持设定颜色。不得把先切固定模式才得到的图用于跟随。共 2 语言 × 2 配置 × 2 用途 × 4 组。对 V3.1、V3.2 的正常交互和下表所有适用状态逐组比对。仅参数剔除、首次失败等独立保护用例无需按窗口重复。
- 按实际方向在跟随明暗往返、固定浅深往返及恢复跟随前后，记录同一实例的输入内容与选择范围、焦点、下拉已提交项、列表当前项与选中集、勾选、滚动值、启用和动作计数。每组都重新交互，不能只在浅色操作后于深色读值。关闭或切换窗口时按当时活动窗口核对焦点，不要求两个顶层同时拥有键盘焦点。

| 对象 | 操作和必留的实际渲染证据 |
| --- | --- |
| 按钮、导航、外观和语音 | V3.2 的按钮状态。导航与外观选项分别测非当前、当前、悬停、按下、键盘焦点及禁用，核对可用动作次数。禁用语音保持可见、弱文、无选中或按压反馈，鼠标、Tab、反向 Tab、空格、快捷键均不触发。 |
| 输入框 | 实测提示文字、正常内容、键盘焦点边线、输入、选择范围及选中底和反色字、禁用。确认禁用输入不改变原文。 |
| 下拉与独立列表 | V3.1 的收起、真实展开、浏览、确认、取消和重开。独立列表分别对正常未选、悬停另一行、点击选中、失焦保留选中、悬停及点击禁用行取行和文字裁片，禁用行无高亮且不替换选择。 |
| 复选框 | 比较同一指示区未勾选与勾选的实际图形，核对正常、悬停、按住、释放、键盘焦点、空格切换、禁用的文字、背景和边线。禁用输入不改变勾选或计数。不能只查 `isChecked()` 或调色板。 |
| 横、竖滚动条 | 从样式子控件实际矩形取轨道和滑块位置，核对正常、悬停、按住、释放、滚动和禁用时的颜色与实际值变化。 |

每格保留脱敏裁片或从当次渲染提取的记录，包含语言、配置、窗口用途、请求模式、活动色、有效主题、DPI 和设备像素比、字体、具体状态、实测颜色及采样区域、几何、操作前后值与次数。主题表常量、固定期待摘要和状态属性都不能单独作为渲染证据。同用途在两个窗口分别取证，再对照同一旧文件的对应位置与独立期望。透明度按实际承载面合成，文字和系统指示器比较使用独立参考区域并剔除光标、抗锯齿边缘。不得用全图相似度掩盖局部差异。

以上仅为离屏通用控件验收。产品主窗口、实际导航竖条、全部页面、应用编辑、真实麦克风热点和托盘没有在本夹具中验收。

### VX · 008 与 009 共用入口

X02 自查和 X04 独立验证各用自己的干净构建树。按 V0 的选项为 `zh_CN` 和 `en` 分别配置，每树依次执行 Debug、Release 的构建、显式翻译检查、发现列表、各已交付组和全量 CTest。按 009 同版任务清单 VX 的隔离进程与因果顺序检查四角色，不沿用 004 的直接退出。每种组合追加 `ctest --test-dir $build -C $mode -R '^process[.]EntryResources[.]' --output-on-failure --no-tests=error`。确认下表三项都已发现并执行，不能只看退出码。正式程序无测试参数，隔离工厂通过受控事件和有界等待复现各时序。不要用固定睡眠、阻塞应用线程或改变会话定时器来安排顺序。

| 009 共用用例 | 008 必须核对的结果 |
| --- | --- |
| `process.EntryResources.SharedStartup` | 核对正式与隔离程序共用入口对象和部署规则，日志与桥在先，每个角色仅建一次会话。中文 Widget 两文件、Service 仅应用，英文均零读。核对成功交付和转送就绪两种到达顺序，缺其一时不初始化，齐备后每个角色仅建窗或自检一次，再宣告本地就绪。真实 17 词中 `Open %1` 空注释按语言正常代入，缺失注释 `tray-action` 保持 `Open MoteDeck`。无正向消歧生产词。退出先销毁消费者再卸载。Receiver、Watchdog 无翻译接入。 |
| `process.EntryResources.EarlyStop` | 中文用可阻塞源和真实 `makeCatalogLoader()`，执行下列早停矩阵。应用线程先停未就绪会话，解除阻塞前取得独立事件回执，不能抢先析构、拆桥或宣告就绪。英文在异步就绪前停止，零槽、零读、零回收。启动 `NotApplicable`、清理 `Succeeded`、退出 0。 |
| `process.EntryResources.LoaderOutcomes` | 中文分别在提交前拒绝、真实启动抛出或返回无效或 deferred、真实取值抛出、单文件读取失败、代理交付失败时核对下列断言。隔离工厂另验消歧索引。英文不进入读取分支，确认主动英文及零任务。 |

**早停矩阵。** 使用 009 的隔离事件，记录受理点、真实 `launch/get`、代理可终结、回收通知、会话停止和析构、资源清理确认、拆桥及进程结果的顺序和所属线程。会话实际 `ready`、向宿主转送、角色初始化、本地就绪和业务受理分别计数。

1. 中文对已受理但管理线程尚未 `launch`、已启动且读取中两个位置各设放行点。每个位置覆盖主循环仍运行和主循环外部提前返回后按 009 第 5 节运行收尾循环。锁存停止后先收到应用线程停止确认和独立投递事件的回执，再解除阻塞。此时尚未提交的请求均已取消一次，无就绪。放行后即便受理时已临近停止，管理线程仍 `launch` 和 `get` 各一次、交付一次、确认一次。提前结束主循环不能使通知丢失或被消费两次。
2. 分别在读取完成与停止交界、已回收而就绪尚未转送、资源就绪而回收通知尚未到达时先锁存停止再放行另一事件。禁止迟到初始化、进程就绪或业务受理。资源尚未终结时取消，已终结不重报。安装中由隔离注册器同步请求停止，确认 B2 返回后撤销本次注册，安装与回调退出后才析构。所有路径先确认资源清理，再拆桥、关日志和退出管理线程。正常路径不能靠强制提前返回主循环才能完成。

**读取与交付结果。** 以下使用外部退出码 0，其他入口条件正常。核对 009 的 `EntryResult`、实际退出码、进程清理和退出日志，资源结果用 B 的内存观察者单列。

1. 提交前未受理不启动、不回收，B 为 `WorkerStart`。已受理而启动失败的分项同为 `WorkerStart`，没有真实异步取值。真实 `get` 抛出时各请求项为 `ReadException`。后两组都把普通结果兑现并发一次成功回收通知。单文件读取失败时核对 D 的逐项保留或撤销。未早停且代理交付正常时，按 B 语言结果初始化一次，启动与清理均 `Succeeded`，退出 0。
2. 在真实 `get` 完成后、`set_value` 前让隔离交付器抛出。确认独立失败状态先于释放未满足的 promise，随后每轮只发布一次失败回收通知。分别强制下表三种次序。三者均不得建窗、自检、宣告本地就绪或受理业务。`cleanup=Failed`，`process.cleanup` 为 `failed / stage=cleanup / reason=unavailable`，`process.exit` 为 `failed`，MSVC 实际退出 1。

| 次序 | 控制与判据 |
| --- | --- |
| 先见代理异常 | 仅让管理线程在释放 promise 后有界暂缓发布失败通知，等应用线程实测各请求项 `ReadException`、资源 `ready` 一次且已转送给宿主。确认尚未初始化再放行。启动 `Failed`，终态不改为取消。 |
| 宿主先见失败通知 | 具名转送器暂存送往宿主的 `ready`，正常发布失败通知。宿主先锁存失败、立即停止并撤销转送，释放转送点后宿主零次消费就绪。B 已提交时可观察到 `ReadException` 与一次资源 `ready`，未提交时仅取消且无资源 `ready`。按实测先后逐项核对，启动 `Failed`。 |
| 应用先停 | 在读取尚未完成时停止，再放行真实读取和交付异常，验证资源只取消一次，无迟到就绪。另测管理线程已锁存失败、应用尚未收到通知时先停，再放行通知。两者启动均保持 `NotApplicable`，清理失败不得被先停吞掉。 |

**索引传递。** 仅 `LoaderOutcomes` 的隔离 Service 工厂使用 V2-R K 的 `full / no-action / no-default / no-first` 四份应用 QM 和同一完整测试表。按方案 X 经受审槽移交整个结果，经真实注册器在应用线程查询。先对照独立 UTF-8 期待表分别检查空注释和 `tray-action`，再检查仅缺后者、仅缺前者时缺键回英文且兄弟项可用。`no-first` 验证 `Pair / a-second` 仍命中、`z-first` 回英文，`Same` 同文歧义退回英文并保留 `InstalledWithGaps / BadEntry`。不改生产 TS、部署目录或 17 词的真实期待。

再跑 B04 的 V1、V2、V2-R，核对共享部署、单目标构建、两配置启动及 Release 导入和体积。双方独立记录引用同一 X02 版本和 X04 证据。X 不替代 F02、I01 或 I02。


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
  5. 重跑 V2-R K。分别对带缺省词、无缺省词、同组两词译文相同的副本删改一条或只改顺序。保留一条空注释停用历史项触发 Qt 保留完整消歧键。增加同源不同上下文、复数、占位符非法或仅空白的同组项。核对明确的物理键仍可用，缺失和歧义项不借用其他译文，实际按钮及未受影响的菜单项仍正确。按 D 区分正常未命中、`BadEntry` 和 `Format`，恢复完整版本后重跑。
  6. 重跑 V2-R P。长目录精确文件分别缺失、拒绝共享读取、读取异常，工作目录保留有效同名译本，按 `Missing / Access / Io` 及 B2 核对回退，恢复后重试。真实 UNC 长目录只用已有且授权的隔离共享，沿用短名进程和两条实物路径检查，不创建共享或更改系统长路径策略。未具备条件标待实测，不用路径字符串断言代替真实 UNC。
- [ ] F03 · AC-06、AC-07、AC-08、AC-09 · 前置 C04，多 DPI 页面另需 I02。扩展 UI 测试与受控 `StyleSource`，交付下列实测及 V3 回归证据。
  1. 用 V3 同一构造路径和临时外部 QSS 诱饵，在新测试进程逐项传入 `-stylesheet path`、`--stylesheet path`、`-stylesheet=path`、`--stylesheet=path`、重复项及含空格路径。核实传给 Qt 的参数中没有这些项。触发实际应用样式初始化，检查首次内嵌读取前与强制首次读取失败后 `styleSheet()` 为空，控件呈现与无参数的 Qt 默认对照一致，未应用诱饵。正常应用后仅有两份内嵌表。
  2. 分别令三表缺失、不可读、空、UTF-8 无效或字节变动。检查失败保留旧表、字体和控件值，同请求重试恢复及一次恢复事件。在样式副本故意产生源语法错误，确认渲染告警检查能检出，修正后重跑。
  3. Windows 100%、125%、150% 缩放下对照两种语言和三种模式，记录字体、文字边界、焦点和禁用区域。真实系统明暗切换单列 Windows 版本、切换前后活动 `Window` 色、`paletteChanged` 是否到达、实际主题、后建输入提示色及控件状态。若 `COLOR_BTNFACE` 未变，记录平台观察与未覆盖项，不用离屏信号模拟替代实际变色证据。

### V5 · 真实接线、桌面与发布

- [ ] I01 · AC-04、AC-05、AC-06、AC-08、AC-09 · 依赖 B04、C04、X04、002 T02a/T02c。T04c 先同步 005 和入口规格、方案、任务并独立审查，按 D 扩展受控事件目录及适配器，复用 005 接收端。仅在此契约通过后核对 Debug、Release 真正启动、过滤和清理记录。分别验证两译本成功、缺失、任务不可用、安装后撤销、样式恢复、日志不可用。屏蔽前后行，单条终态仍须辨认具体资源、结果和适用模块错误码。复核普通日志、降级输出和导出不含合成敏感值。集中故障与 F02、F03 同步。不得以观察者结果代替实际适配验收。
- [ ] I02 · AC-01、AC-04、AC-05、AC-06、AC-07、AC-09 · 依赖 A04、B04、C04、X04 和相应 T04b–T04f 交付。由 001 T06、002 T11 在同一 DPI、主题、档案和配置下对照 v0.4.9，分别检查冷启动、隐藏重开、实际托盘、外观读取与保存、未连接与连接、设备选择、按键编辑、弹窗及禁用语音导航和两页麦克风热点。保持 14 键可操作。模拟、离屏、Windows 桌面、遥控器分别留证，实机未做标待实测。
- [ ] I03 · AC-02、AC-03、AC-10 · 依赖 C04、X04，关闭测试复核随 002 T13，正式包另需 001 T08。按 [002 的关闭测试命令](../002-client-architecture/tasks.md)用新目录分别配置两种语言，显式指定 `-DBUILD_TESTING=OFF`。构建 Release 并执行 `cmake --build $build --config Release --target motedeck_check_translations --verbose`。应正常重新提取、独立编译并核对产物，未获取或链接 GoogleTest。中文生产目标可生成和使用 B3 键表，英文生产目标不依赖该工具。隔离副本故意缺一译项时显式目标须失败，恢复后重跑。发布前复核相同检查、中文部署、英文无中文运行要求、四程序依赖、许可材料、解包和压缩字节差、无开发工具 Windows 启动及样式。缺项不能用开发机结果代替。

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
| B 第二轮，A4、B1–B2、D、V2、F02/I01 | `review_008`，2026-12-27，`PASS`。二审版本见下文。 | `implement_008b`，2026-12-27，[B02 实施交付清单](#b02-实施交付清单) | `code_review_008b`，2026-12-27，首版 `CHANGES_REQUIRED` | 未启动 | 核对 R1、R3、R4、R7。A01-R 独立复审确认 B2 与 F02 的空白夹具及空值长度标记处理。 |
| B 修订 K，B2/B3、V2-R K、F02 | `review_008`，2026-12-27，`PASS` | [B02-RK](#b02-rk-消歧键交付) | `code_review_008b`，`PASS` | verify_008b，PASS | 消歧匹配与 A 已验边界 |
| B 修订 P，B1/B4、V2-R P、F02 | `review_008`，2026-12-27，`PASS` | [B02-RP](#b02-rp-长路径交付) | `code_review_008b`，首轮 `CHANGES_REQUIRED`，见 [P 测试数据修订](#b03-分项首轮结论与-p-测试数据修订) | verify_008b，PASS | 测试数据修订后 B03 PASS，真实 UNC 待 F02 |
| B 合版 | K、P 同版 PASS | B02-RK/RP 合版及 P 测试数据修订 | code_review_008b，PASS | verify_008b，PASS | 见 B04 独立验证记录 |
| X 首轮 · 008 和 009 | `review_008_009_entry`，2026-12-27，双方 `CHANGES_REQUIRED` | 未开始 | 未开始 | 未开始 | X-R1 至 X-R3 |
| X 修订 · 008 和 009 | X01 双方同版独立复审 `PASS` | X02 和首审修订见本页末尾 | X03 首审 `CHANGES_REQUIRED`，修订版独立复审 `PASS` | X04 隔离 `PASS`，主仓正式回归 `PASS` | 见 [009 主工作区回归](../009-process-integration/tasks.md#009-x-主工作区正式集成回归) |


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
| AC-01 | A04 V0/V1/V1-R 隔离验证通过 | F01、I02 待验证 |
| AC-02 | A04 V0/V1 隔离验证通过 | F01、I03 待验证 |
| AC-03 | A04 V1/V1-R 隔离验证通过 | F01、I03 待验证 |
| AC-04 | B04 V2、V2-R P 和 X04 隔离通过 | F02（含真实 UNC）、I01、I02 桌面待实测 |
| AC-05 | B04 V2、V2-R K/P 隔离验证通过 | F02、I01 回退待验证，I02 桌面待实测 |
| AC-06 | C04 V3、V3.2–V3.3 离屏验证通过 | F03、I01、I02 待验证 |
| AC-07 | C04 V3、V3.1–V3.3 离屏验证通过 | F03、I02 桌面及遥控器待实测 |
| AC-08 | C03 防护审查与 C04 V3 初次回退、旧样式保留及恢复通过 | F03、I01 异常及恢复待验证 |
| AC-09 | B04 V2、V2-R 与 C04 V3 记录器及隐藏入口通过 | F02、F03、I01、I02 真实诊断待验证 |
| AC-10 | A04、B04、C04 独立构建、部署与依赖检查通过 | F01、I03 体积和干净机待验证 |
| AC-11 | [X04](#x04-独立隔离验收) 与 [主仓集成回归](../009-process-integration/tasks.md#009-x-主工作区正式集成回归) 均通过 | F02、后续真实接线和桌面回归待验证 |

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

V1-R 详细日志见 fixture2-logs/，双语言资源复跑见 isolated-regression/。源码和工具变体均位于独立副本，受审实现与 Qt 安装均按验证前版本保留。git diff --check 以及 15 份文件的尾部空白和文件尾换行检查通过。主仓同步、同版复核及集成后的最终回归待执行。F01/F02 集中异常、B/C、真实托盘和桌面对照、实机、实际发布材料和干净机验证仍待各自任务。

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

### B02 实施交付清单

B01 由 `review_008` 于 2026-12-27 完成独立二审，结论为 `PASS`。二审版本的三份摘要为本页上文所列的 `2DC2B0F94442`、`C98C854F27D2`、`3206E4A8FAFE`。A01-R 的独立复审另外确认了 B2 与 F02 第 2 项的单条空白和整份空值长度标记场景。

实施位于 detached 工作树 `.build/work-008b`，基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。B02 从 A04 通过的 `.build/work-008a` 照录 A02-R 的 15 份实施文件和三份文档，逐份核对 SHA-256。作为 B 输入的 `spec.md`、`plan.md`、`tasks.md` 摘要前 12 位分别为 `08E3985841AF`、`896FF04EA586`、`36CF8C001AD4`。本页随后回填 B01 和 B02 记录。

以下是相对已验 A 的 14 份实施文件。`tests/CMakeLists.txt` 的前值见 A02-R 清单，其他 14 份 A 实施文件沿用原摘要。规格增量为本页记录，共 15 份 B 文件，可独立交审和提交。

| 仓库相对路径 | SHA-256 | B02 内容 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `DD5DB6A84587B043B6CEC85BFEE3DB83FC2154F46A329E20DE2B52E4E5153D29` | 新增 Qt Core 静态翻译库，向 Widget 和 Service 接线。构建语言仅传入翻译目标的私有编译定义。 |
| `apps/windows/motedeck-cpp/src/app/widget_main.cpp` | `572244F942EE66EF360B35C852724617A8E216ADD31A8267CFF6F585A6DDF5AD` | 翻译就绪后创建隐藏主窗并调度退出，窗口先于译者销毁。 |
| `apps/windows/motedeck-cpp/src/app/service_main.cpp` | `FFF051A89153E1ED22BC88942695525FC8EC23BFEF980BE2F61570B573C1FD26` | 翻译就绪后运行原业务自检并调度退出，继续使用 QCoreApplication。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_source.h` | `5F224068841C308AFF30F8EDCE726814E518A79C489DA280DC566D7D8499B611` | 定义受限的读取源、读取结果及生产工厂。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_source.cpp` | `D7FB95ABFFEFC2CB40A3A5BFBD34485ADC72060639637D937CF36A7CDAD84B7E` | 从程序目录按固定文件名打开，核对文件大小和完整读取，返回封闭结果。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_loader.h` | `5A5021597C5CA70319FF00BD3D075C4B7EF0EE51E1A7EA5DECA38C73C706AC80` | 定义唯一异步结果及可替换的译者装入、安装和移除接口。 |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_loader.cpp` | `3011C474E3A6F859080FEFD054BD382B6B38C51D4733F2C79B264E90A452BA35` | 汇总每份译本的异步读取与 A4 结构检查，以同一快照装入 Qt。 |
| `apps/windows/motedeck-cpp/src/app/resources/resource_notice.h` | `DFC0DFAE180E87DC8AF100C28B8B6C98ED01A2537D962D72D2E6F50CDE91023D` | 定义资源、结果和错误码枚举及值观察者。 |
| `apps/windows/motedeck-cpp/src/app/resources/translation_session.h` | `E211FFB362BDFD055699C5A021B5E010E9784BE1BF6737B8B286934C08AE82A3` | 定义会话、两个角色、状态和结果。 |
| `apps/windows/motedeck-cpp/src/app/resources/translation_session.cpp` | `EB27C34FF08C140D2D15D321D99D1374BDDA8AD37F6264E684D2648B9E17D12A` | 管理读取、应用线程注册、上下文适配、逐条回退、撤销、取消和逆序清理。 |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `2C754F6AC4CA9BDBBD3C7C06FAA9B6A8F28470758F2C228A4BA29482DA907088` | 将资源和 UI 测试链接到同一翻译库并共用部署目标，从资源测试移除重复编译的守卫。 |
| `apps/windows/motedeck-cpp/tests/resources/session_test_support.h` | `0785A8E22FFBE31FEC2C7EA7A810E538714A822576BC4CF1E7456CE48877751D` | 提供有界事件循环、独立词条数据、区位与目录夹具、读取及观察记录。 |
| `apps/windows/motedeck-cpp/tests/resources/translation_session_tests.cpp` | `F90AB03D6DD377978D156DBF924322AA61D97214AE0F4C5CD639845A77122D7A` | 验收 Service 菜单取词、进程会话占用、语言选择、销毁与复用。 |
| `apps/windows/motedeck-cpp/tests/ui_tests.cpp` | `90F6C85F594466DA31B3A524A518D4E218A4408553962DD53A965922FCA18A4F` | 验收 Widget 建窗时取词、真实标准取消按钮、诊断顺序和卸载。 |

实施自查使用 CMake/CTest 3.24.2、VS 2022 v143 x64、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、Qt 5.13.2 MSVC x64 及固定 GoogleTest v1.14.0 本地归档。中英文使用隔离副本中的 `.build/b02-zh` 与 `.build/b02-en`，各自保留 `selfcheck-*` 日志。

| AC | 自查方法与结果 |
| --- | --- |
| AC-04 | 中英文 Debug、Release 的 `resources.TranslationSession.ServiceBeforeMenu` 与 `ui.TranslationSession.WidgetBeforeWindow` 通过。模拟英语区域和变更工作目录后，菜单、导航及设备和主题文字在就绪后首次取值，销毁并重建消费者仍符合独立期待表。离屏使用真实 `QDialogButtonBox::Cancel`，中文为“取消”，英文和卸载后为 Cancel。 |
| AC-05、AC-09 | 四种组合的 `resources.TranslationSession.Lifecycle` 和 `ui.TranslationSession.Diagnostics` 通过。模拟中文区域并从不同工作目录运行。内存观察记录器核对线程、资源顺序、终态后一次就绪、重复启动与停止、逆序卸载及无观察者时的等价结果。英文提供可通过 A4 的中文应用夹具时读盘次数仍为零。工作目录诱饵位于测试临时目录。F02 集中异常待执行。 |
| AC-10 | 每种组合执行 `cmake --build $build --config $mode --parallel 4`、`cmake --build $build --config $mode --target motedeck_check_translations --parallel 4`、`ctest --test-dir $build -C $mode --output-on-failure --no-tests=error`。四次检查各核对 17 条译文，四次 CTest 各 11/11。使用 Windows 平台插件启动四个真实入口，16 次启动均在 10 秒内退出 0。受审 TS 的摘要及 UTC 修改时间 `2026-12-26T21:14:16.9164232Z` 与 A 副本一致。 |
| AC-10 依赖与体积 | 同语言同工具链下相对 A，中文 Release 的 Widget 为 89,600 字节（+69,120），Service 为 83,968 字节（+69,120）。英文 Release 的 Widget 为 81,408 字节（+60,928），Service 为 76,800 字节（+61,952）。Receiver 与 Watchdog 两语言均为 14,336 字节（增量 0）。中文两份部署译本合计 118,418 字节，与 A 一致。英文外置译本为 0。`dumpbin /DEPENDENTS` 确认 Widget 直接导入 Widgets 和 Core，三后台程序仅导入 Qt Core。Widget 和 Service 增加对已有 Qt Core 依赖中 `MSVCP140.dll` 的直接导入，Service 另直接导入其已有 UCRT 字符串 API 集。这两项原已由 Qt Core 引入。Release 沿用 qtmain 的 LNK4099 警告。 |

首版交付时，B03 全新 Sol 代码审查和 B04 另一位 Sol 的同版独立验证待执行。C、F02、I01、I02 及实际发布由各自任务留证。

### B03 首轮代码审查与本轮设计处置

`code_review_008b` 于 2026-12-27 对 `.build/work-008b` 的 B02 进行静态审查，结论 `CHANGES_REQUIRED`。基准 `e2f511f`，受审三份文档 SHA-256 前 12 位依次为 `08E3985841AF`、`896FF04EA586`、`58C4F3AFFE8A`。实施文件为上方 B02 清单 14 项，另有任务记录。下列为 `t04a_design` 同日在 B 副本的设计修订，未改已验 A 或 B 实施文件。复审版本随本轮清单交付。后续逐次追加方案审查、实施版本、代码复审和独立验证结果。

| 意见 | 复现与影响 | 处置及待验范围 |
| --- | --- | --- |
| K · AC-05、AC-09、AC-10 | `translation_session.cpp` 只检查基类已经回退后的文字。同上下文和 `Open %1` 缺少 `tray-action` 可借用空注释译文。Qt 编译又可能省略首项注释。 | B2/B3 保留生产逻辑键、核对 A4 快照中的物理键。V2-R K、F02 第 5 项。仅复用 A 的 `readTs` 和 `CheckedCatalog`。若需改 A 接口、守卫或 QM 格式，须先单列 A 后续规格、独立审查并验证，不能在 B 直接改动。 |
| P · AC-04、AC-05、AC-09、AC-10 | `catalog_source.cpp` 转换分隔符后直接打开，约 238 字符的实际目录可使两个译本超限而程序本身仍可启动。 | B1/B4 明确扩展绝对路径与原错误分类。V2-R P、F02 第 6 项，路径转换、本地进程与实际 UNC 分开记录。 |
| 后续 X · AC-11 | 009 A 的共享入口、管理线程和 004 直接退出入口有差异。 | 与 `t02c_design` 对齐 X01–X04 和 VX，独立于本轮 K、P。未审、未实施、未验证。 |

### B02-RK 消歧键交付

`review_008` 于 2026-12-27 对 B01-R 的 K、P、V2-R 和 F02 设计分别给出 `PASS`。受审 `spec.md`、`plan.md`、`tasks.md` 摘要前 12 位依次为 `C223F8000961`、`194F6B379036`、`4CFB34884E99`。修订在 `.build/work-008b` 完成，HEAD 为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。两项均基于上文 B02 首版交付，其任务记录摘要前 12 位为 `58C4F3AFFE8A`。

K 先于 P 实施，共 17 份实施增量。生产使用经 A4 检查的应用 QM 建索引，物理显式键直接命中，省略注释的记录按完整 TS 的逻辑键和摘要唯一归属。构建图为 Qt Core 键表工具和 TS → 每配置的私有生产头 → 翻译静态库 → Widget、Service。英文产品只使用空逻辑键表。测试用同一工具生成独立键表，并用同版 `lrelease -nounfinished -nocompress` 编译六套合成 QM。

| 相对首版 B02 的实施路径 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | `6553D39FD35DA93B821DEF18F0C51FCDE71CD44FC74E68518460E0196FF0307F` |
| `apps/windows/motedeck-cpp/src/app/resources/GenerateCatalogKeys.cmake` | `78847B5229F21F711AD06C498AEFA8BB2EE474224313963EBEAE43071B91C4A6` |
| `apps/windows/motedeck-cpp/src/app/resources/application_key_index.cpp` | `AC5DF42615E5129655CFC8C47EC901EB874559A60173253D45FA29F425018191` |
| `apps/windows/motedeck-cpp/src/app/resources/application_key_index.h` | `BF40260C5886EE89934D1251A67C15DBBD8AB0E9EF74E0BF71BECB5810EECCD1` |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_loader.cpp` | `249A93AB80DA52ED134EDD2F19AA4FA2152622C2AB4647192BB44CE7EE87F0F2` |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_loader.h` | `7B3C7B76CFF02B90FBB1E529475D5ED0D0872372F69E5C3B45237ED519F85DC2` |
| `apps/windows/motedeck-cpp/src/app/resources/translation_session.cpp` | `A2C99FE949B4FBB621CCF87F0193273A65209D048D79769A5B885415AEA9A737` |
| `apps/windows/motedeck-cpp/tools/translations/catalog_keys.cpp` | `C3BCE4756E38D42CC783C3BCB22AD818DBDA8356DBE520FAFE7F8A62995824AC` |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `066061BD2DFBE7ED9EEF839BAA96F1E076956D923A1B6805F3F0391B6C1D91E8` |
| `apps/windows/motedeck-cpp/tests/resources/exact_key_tests.cpp` | `E7AA4731B4DD9775ED1705B145A64430C2775D47ECA954F0FCB4E96EF94D1538` |
| `apps/windows/motedeck-cpp/tests/resources/keys/full.ts` | `1ADD1A89241CBF39E14E6F9B52FBAAE6ECCFC85AD646E6DBD38F072A584191F1` |
| `apps/windows/motedeck-cpp/tests/resources/keys/no-action.ts` | `036ECD9DDF12F7CCFAAA2E54CAD3AD90806181013C9234007BB47561BCF2BF51` |
| `apps/windows/motedeck-cpp/tests/resources/keys/no-default.ts` | `415BC696E1B4367F22E4CBB6B94B48449C5AF069F8FE132322F4D43701D419EB` |
| `apps/windows/motedeck-cpp/tests/resources/keys/no-first.ts` | `A010D6FBC0339E406541070C1A72BE8E0E3180B4FC0E9C19CCC444C4072842B4` |
| `apps/windows/motedeck-cpp/tests/resources/keys/no-second.ts` | `F360CF37520A8BEA54E14DE57383FC304010ACE7FC1E36C017F423C00AF3E062` |
| `apps/windows/motedeck-cpp/tests/resources/keys/explicit-sibling.ts` | `43C5EBE6F2225EC0CB24BDFE5E17719648C3763A86D5DEB4624C0FF3D6D63829` |
| `apps/windows/motedeck-cpp/tests/resources/keys/expectations.tsv` | `6328730F496B1F8D52369F8F6C65B7EEB44D749A7EE9A0803E559FBD977AE998` |

- 中英文 Debug、Release 的 `cmake --build $build --config $mode --parallel 5` 和全量 CTest 各 13/13（`.build/b02-{zh,en}/rk-*.log`）。`ExactKeys` 对照首版 Qt 缺省重试，验证两种缺键方向、空注释、未知注释和停止后英文。`StrippedComment` 验证反字典序的省略位置、单一带注释键、同文完整组、同文歧义的 `BadEntry` 以及物理注释明确的兄弟项。英文读取任务次数为零。
- 在本副本的 `.build/rks` 中加入合成的可提取带注释调用，显式维护、补译后核对 18 条。用正式生成表与真实加载器检查完整及仅漏 `tray-action` 的部署副本，两个测试均通过。改消歧译稿后私有头和 Widget 更新。改无消歧译文后仅 QM 更新，私有头和 Widget 的摘要与修改时间一致。TS 截断时单建 `motedeck_translations` 失败，诊断指出输入 XML 错误，恢复后目标和显式检查通过。独立构建树分别只建 Widget 或 Service，各自的 Debug、Release 都得到二份原名 QM。证据见 `.build/rk-source-selfcheck.log` 与 `.build/rks-w/rk-malformed.log`。
- 原受审生产 TS 仍为 17 条，SHA-256 为 `BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599`，UTC 修改时间为 `2026-12-26T21:14:16.9164232Z`。原 A 工具、守卫、TS 和 QM 部署协议沿用 A04。

### B02-RP 长路径交付

P 相对首版 B02 有以下 3 份实施增量，与 K 路径集合无交集。路径转换只接受捕获的绝对安装目录与受限目录项，按 Win32 扩展盘符或 UNC 路径打开。生产读源保持无参工厂和原错误分类。

| 相对首版 B02 的实施路径 | SHA-256 |
| --- | --- |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_path.h` | `38B2C355FFD637547D9C0B20A88E572464B2AB71E804F99C6925FEA20AE2C130` |
| `apps/windows/motedeck-cpp/src/app/resources/catalog_source.cpp` | `DC6CC74AF90118C5AD52B46BBBDA64B090730747BE9C9B900912D576D6370787` |
| `apps/windows/motedeck-cpp/tests/resources/translation_session_tests.cpp` | `A123BD307E3D405F44BA9D44C27A0F72C64A48143995D467938BD2C498473C0C` |

在隔离的 `.build/rps` 源码副本核对共享源文件恢复为 B02 的原摘要，只保留 P 增量。中英文分别在 `.build/rps-zh` 和 `.build/rps-en` 单建资源测试。以 `--gtest_filter=TranslationSession.Deployed*:*LongDirectory` 运行四种组合，各通过 3 项。子进程只执行一个 `DeployedPair` 并退出 0。本地安装目录、短名程序、Qt QM 和应用 QM 分别为 238、244、263、269 个 UTF-16 代码单元。工作目录含两个同名无效文件。中文两份长路径文件实际打开，英文两角色零读取。盘符和 UNC 前缀的纯路径用例通过，真实 UNC 属 F02 待实测。证据见 `.build/rps-{zh,en}/p-*-cases.log`。

### B02-RK/RP 合版交付

合版以两份实施清单的并集为准，共 20 份实施文件，另含本页任务记录。K 和 P 的源码摘要与各自清单一致。独立代码审查可分别使用本副本内的 .build/review-k 和 .build/rps。B01-R 受审的 `spec.md`、`plan.md` 摘要保持一致。实际代码复审和独立验证分别交 B03、B04。

仍用原 B02 的 Qt 5.13.2 MSVC x64、CMake/CTest 3.24.2、VS 2022 v143 x64、Windows SDK 10.0.26100.0、固定 GoogleTest v1.14.0。合版中英文 Debug、Release 各执行全量构建、`motedeck_check_translations` 和 CTest。四次分别检查 17 条译文，各通过 16/16。四个真实入口共 16 次启动均在 10 秒内正常退出。证据见 `.build/b02-{zh,en}/combined-*.log`。

| 语言 | Widget Release 字节（相对 B02） | Service Release 字节（相对 B02） | 两份外置 QM 合计 |
| --- | ---: | ---: | ---: |
| 中文 | 104,960（+15,360） | 98,816（+14,848） | 118,418 |
| 英文 | 95,744（+14,336） | 90,624（+13,824） | 0 |

Receiver、Watchdog 的 Release 均为 14,336 字节。`dumpbin /DEPENDENTS` 显示 Widget 直接导入 Qt Widgets 和 Core，三后台程序仅直接导入 Qt Core。Release 键表生成工具为 40,960 字节，位于构建工具目录。Release 沿用 qtmain 的 LNK4099 警告。B03、B04、C、X、F02 和实际日志接线的验收状态见各任务。

### B03 分项首轮结论与 P 测试数据修订

`code_review_008b` 于 2026-12-27 独立复审 K、P 及合版。交审三份文档的 SHA-256 前 12 位依次为 `C223F8000961`、`194F6B379036`、`D16DD0FDA810`。K 的结论为 `PASS`。P 与合版为 `CHANGES_REQUIRED`。唯一修改项是 `DeployedPair` 将两条中文期望写入测试源码，须按 A2 和 V2-R P 改用独立 UTF-8 数据。

P 的测试修订复用 A04 的 `tests/resources/catalog_expectations.tsv`。CTest 的普通配置目录会在资源测试构建时把表放到可执行文件旁。`LongDirectory` 把同一份表复制到短名子进程旁，`DeployedPair` 只以自身程序目录定位表，并按上下文与源文选取对应语言列。K 的隔离审查版本沿用上一个清单。下表列出当前 P 和合版相对上一轮的两份文件，两者的 CMake 摘要分别记录。

| 实施文件 | P 独立版本 SHA-256 | K/P 合版 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | `4750B51BF2C2866E3514687893CC794AA756E565CD926144D8B45AC026258D69` | `C94C91EA2AF9C0FE2059C0B2847EF332A64697F7A29911E80DE000EE3E3ED6BE` |
| `apps/windows/motedeck-cpp/tests/resources/translation_session_tests.cpp` | `2A710EE3959674F110E2A3D3F109DE03AFF799D28588D808EF1C43570A13C682` | `2A710EE3959674F110E2A3D3F109DE03AFF799D28588D808EF1C43570A13C682` |

P 独立审查副本为 `.build/rps`。中英文 Debug、Release 单建资源测试，各通过 `DeployedPath`、`DeployedPair`、`LongDirectory` 三项。合版在原中英文构建目录重跑两配置的全量构建、显式译文检查和 CTest，各通过 16/16 并核对 17 条应用译文。各配置随测试部署的 TSV 摘要均与 A04 原件 `8B8EB874AAB3AC0C55FAADA7B5BB45CED9897C7FA7B1B5C68866EA1535E12528` 一致。证据为两组构建目录中的 `rp1-*.log`。P 和合版的 B03 修订复审待执行。

### B04 独立验证记录

2026-12-27，verify_008b 在隔离副本 .build/work-008b 验证 B04，结论 PASS。基准 e2f511f，验证前 spec.md、plan.md、tasks.md 的 SHA-256 前 12 位分别为 C223F8000961、194F6B379036、C3487D73CB18。code_review_008b 在 P 改用独立 UTF-8 期待表后对 K、P 及合版的 B03 结论均为 PASS。对照 A02-R、B02、K/P 增量和最终修订，核对合版 41 份实施文件的 SHA-256，包含本轮 B 的 K/P 合版增量 20 份。另核对只读的 .build/review-k 和 .build/rps 中独立分项实施清单。同版使用 CMake/CTest 3.24.2、VS 2022 v143 x64、MSVC 19.44.35214.0、SDK 10.0.26100.0、Qt 5.13.2 MSVC x64。MOTEDECK_GTEST_ARCHIVE 指向只读固定归档，SHA-256 为 8AD598C73AD796E0D8280B082CEBD82A630D73E73CD3C70057938A6501BBA5D7。证据路径相对隔离副本。

| 方法与 AC | 独立执行及结果 |
| --- | --- |
| V0、V1 · AC-10 | 在 .build/vb/{zh_CN,en} 按 V0 新建 VS 多配置树，中文用缺省、英文显式 -DMOTEDECK_DEFAULT_LANGUAGE=en。四种语言和配置组合的全量构建、motedeck_check_translations、CTest 发现、四个分组及全量均退出 0。每组发现 16 项并通过 16/16，core、buttons、resources、ui 分别为 3、1、9、3，无跳过或超时。每次显式检查核对 17 条，同前缀独立 lrelease -nounfinished -nocompress 的 QM 与生成文件逐字节一致。resources.Catalog.SourceAndDeployment、resources.Catalog.PlaceholderSyntax 四次均通过。受审 TS 的 SHA-256 恒为 BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599，UTC 修改时间恒为 2026-12-26T21:14:16.9164232Z。普通构建无 lupdate，VS 项目显示应用 QM 的唯一生成目标 motedeck_qm。中文 bin、tests 各配置目录中的应用与 Qt QM 分别为 1,078 和 117,340 字节，摘要各自与生成文件和 Qt 原件一致。英文 bin、tests 无译本部署目录。证据见 .build/vb 各配置日志与 artifacts/。 |
| V1 单目标、维护与 V1-R 回归 · AC-10 | .build/vs 的两个新树分别只建 MoteDeckWidget、MoteDeckService，各跑 Debug、Release 首建及重建，均退出 0，另一程序未生成。每轮两份部署文件、键表和程序的摘要及时间一致。只在 .build/vsrc 的临时源码副本执行显式更新，无修改的首次维护保留原 TS 摘要和时间。加入头、C++、UI 各一项，恰三项待译，补齐后显式核对 20 项，lconvert 回读三条与期待一致。截断 UI 令原始 lupdate 退出 0 并报告解析错误，仍提取 17 键，显式检查和维护分别退出 1，原稿摘要及时间一致，修复后均退出 0。非法占位符、活动长度变体分别退出 1，恢复后各通过 17 项。停用长度变体合法，仍为 17 项且 QM 摘要一致。证据见 .build/vs/<角色>/<配置>-proof.log 与 .build/vf/ 各相应日志。 |
| V2 · AC-04、AC-05、AC-09 | 四种组合均通过 ServiceBeforeMenu、WidgetBeforeWindow、Lifecycle、Diagnostics。Core 菜单和离屏小窗均在就绪后首次取词，重建取词对象仍符合双语期待。实际 QDialogButtonBox::Cancel 中文为“取消”，英文与清理后为 Cancel。两套区域和不同工作目录模拟通过。记录器证实中文 Widget 按 Qt、应用各读一次，Service 只读应用，英文两角色零读且只报一次英文正常终态。真实读取在工作线程，装卸和通知在应用线程，终态后一次就绪，重复启停不重复通知，销毁消费者后逆序卸载。四个正常入口在隔离目录用 Windows 平台插件启动，共 16 次退出 0，最长 316 ms，低于 10 秒上限。证据见 .build/vb 各配置的 resources、ui 日志与 artifacts/startup-dependents.tsv。 |
| V2-R K · AC-05、AC-09、AC-10 | K 独立新树 .build/vkp/k-{zh_CN,en} 对每配置单建 motedeck_resources_tests 并用 CTest -R 运行 ExactKeys、StrippedComment，四组各 2/2。复现无守卫 Qt 对缺少的注释误取缺省项。正式会话通过真实注册器验证两方向缺键、空及未知注释、参数代入、完整同文、删减后的歧义 BadEntry 及可识别兄弟项。英文全源文且零加载。K 入合版后重跑相同定向用例。另在 .build/vsrc 添加独立带注释合成词，经显式更新、补译和检查得到 18 键。Debug、Release 的真实生产索引、正式加载器分别通过完整、仅缺 tray-action、恢复三个检查，缺项只让该项回到 Open MoteDeck。分建 Widget、Service 的两种配置均生成正确私有表及两份 QM。改消歧译文后表与程序更新，改普通译文仅更新外置 QM，表和程序的摘要、时间一致。两配置单建 motedeck_translations 时截断 TS 均以键表 XML 错误退出 1，恢复后该库与 18 项显式检查通过。证据见 .build/vkp 的 cases 日志、.build/vb 的 v2r 日志及 .build/vf/matrix.log、real 和 malformed/recover 日志。 |
| V2-R P · AC-04、AC-05、AC-09、AC-10 | P 独立新树 .build/vkp/p-{zh_CN,en} 每配置单建资源测试并用 CTest -R 运行 DeployedPath、DeployedPair、LongDirectory，四组各 3/3。合版四组定向各 5/5。盘符和 UNC 的纯路径拼接、扩展前缀和非法目录检查通过。本地安装目录、短名 b.exe、Qt QM、应用 QM 实测分别为 238、244、263、269 个 UTF-16 代码单元。不同工作目录放两份无效同名诱饵，子进程仅执行 DeployedPair 且退出 0。中文读取两个实际长路径文件，Service 每轮仅应用，英文两角色均零读。普通配置目录的 UTF-8 期待表摘要为 8B8EB874AAB3AC0C55FAADA7B5BB45CED9897C7FA7B1B5C68866EA1535E12528，子进程从自身目录读取所复制的表。证据见 .build/vkp 的 cases 日志及 .build/vb 的 v2r 日志。 |
| V0/V4 范围内的依赖与防护 · AC-05、AC-09、AC-10 | dumpbin /dependents 在两语言双配置确认 Widget 直接导入 Qt Widgets、Core，三个后台程序仅直接导入 Qt Core。项目图确认翻译库仅接 Widget、Service，中文生产表仅由独立工具目标生成，英文产品无生产表依赖。校验器、测试夹具及 GoogleTest 均在独立构建目录。核对生产入口的消费者生命周期、读取前结构守卫、固定资源类别、错误码与回退路径，以及源码格式和第三方说明。四个 Release 入口均有独立 PDB，沿用 Qt qtmain.pdb 的 LNK4099。证据见 .build/vb/artifacts/targets.log、startup-dependents.tsv、dumpbin 输出及 Release-build.log。 |

Release 实测及与同工具链 A04、B02 证据的差值均为字节。共享外置 QM 只计一次，测试、开发工具和 PDB 分列。

| 语言 | Widget 实测（相对 A04 / B02） | Service 实测（相对 A04 / B02） | Receiver、Watchdog 实测 | 外置 QM 实测（相对 A04 / B02） |
| --- | ---: | ---: | ---: | ---: |
| zh_CN | 104,960（+84,480 / +15,360） | 98,816（+83,968 / +14,848） | 各 14,336（均 +0） | 118,418（+0 / +0） |
| en | 95,744（+75,264 / +14,336） | 90,624（+75,776 / +13,824） | 各 14,336（均 +0） | 0（+0 / +0） |

完整 009 共用入口由 X04 验证，主仓同步与集成回归另行执行。F02 集中故障与真实 UNC 待实测，I01 真实资源日志、I02 真实托盘及 Windows 桌面矩阵、I03 发布和关闭测试矩阵均留对应节点。此次记录只关闭 B03、B04，008 的后续任务按各自条件推进。

### X01 首轮联审与本轮方案修订

`review_008_009_entry` 于 2026-12-27 对 008、009 X01 分别给出 `CHANGES_REQUIRED`。首轮两侧 `spec.md / plan.md` 的 SHA-256 前 12 位分别为 008 的 `C223F8000961 / 194F6B379036` 和 009 的 `3635E890292F / 6525A0E889E5`。当时两侧任务记录仍在追加，未锁定任务清单摘要。008 本轮修订以 `.build/work-008b` 的 B04 闭合记录为输入，基准 `e2f511f`，修订前 `tasks.md` 前 12 位为 `637A68E868DA`。本次 `t04a_design` 仅修订 X，与 `t02c_design` 对齐约定，A/B 证据和原有行为保持。两侧新文档版本和独立复审结论待交审登记。

| 首轮意见 | 008 修订与复审点 |
| --- | --- |
| X-R1 · 资源异常与交付失败可混淆 | AC-11、方案 X/D 和 VX 区分真实取值与代理交付，按两个条件准入。核对失败锁存、释放 promise、独立回收通知、三种次序、进程终态与日志。 |
| X-R2 · 停止后可能迟收或两线程互等 | X 第 5、6 项和 VX 早停矩阵要求应用线程当场停止并响应独立事件。核对受理未启动、读取中、两条事件循环、通知交界、安装重入和安全析构。 |
| X-R3 · 真实部署和消歧夹具混用，交付检查不全 | X 的链接工厂、X02 自查、X04 和双方 VX 指定真实 17 词与四份隔离译本的不同判据，分开核对资源信号和宿主准入。 |

### X01 双方独立复审

`review_008_009_entry` 对 X-R1 至 X-R3 的两侧修订版独立复审，008 与 009 均为 `PASS`。受审 `spec.md / plan.md / tasks.md` SHA-256 前 12 位分别为 008 的 `FA19DFB2F997 / BDA9C5BB26E6 / CC80530E227E` 和 009 的 `EDF2367F9CCA / B281C1206377 / D117BBF0701B`。009 后续追加 T05 与 X01 记录。见 [009 X01 结论](../009-process-integration/tasks.md#x01-首次联合审查与处置)。

### X02 实施及自查

联合候选位于 detached 工作树 `.build/work-entry-x`，基准 `5105d46c56ee3b4ac01e556f29c5c03fe98785f9`。008 A 的主仓正式验收、008 B04 的独立验收、K/P 的独立交付和 009 A 的 T05 均保留。008 已审的规格及方案与 X01 摘要逐字节一致。

从 B04 原样接入 23 份实现及测试文件，复算摘要与原件一致。原 004 的两份入口有独立历史摘要，联合候选的两个正式入口以 009 A 为底。两处 CMake 共用文件先接已验收的翻译库、生成表和资源测试，再接 X 的工作适配、入口与隔离映像。逐文件版本和两处 CMake 的分步补丁位于候选的 `.build/x-review/`。A 的主词表、守卫、校验、部署及许可文件均与候选基准一致。

四种语言及配置的显式检查各核对 17 条译文，三个 VX 用例各 3/3，进程组各 11/11，资源和 UI 合计各 12/12，全量各 115/115。独立编译的应用 QM 与 A04 的产物及各部署点字节一致。中文 Widget 真实读取两份译本，Service 仅读应用。英文零读取、无运行部署目录。`QDialogButtonBox` 的实际取消按钮、菜单正常和缺注释查询、四份独立消歧夹具均执行。资源及 UI 组重跑 B04 的正式取词、长目录和消歧用例。B04 原有的合成词表变更试验保留在 B04 记录。

启动门槛、两种清理循环、代理交付失败、产物大小、隔离运行及导入见 [009 X02 实施及自查](../009-process-integration/tasks.md#x02-实施及自查)。本节为实施者自查。X03 代码独立审查和 X04 独立验证待执行。

### X03 首审与实施修订

`code_review_entry_x` 对基准 `5105d46c56ee`、清单 SHA-256 `EFB05E3B94AF01A9BAA30A15851BA39110CC609E7402CBF032CE74EBCFCC4644` 的联合候选给出 `CHANGES_REQUIRED`。首审确认两项隔离证据缺口。就绪先到的两个场景需要宿主实际检查后再放行。失败回收先到的场景需要在完成停止后，由独立事件尝试先前暂存的就绪。原 B04 的资源、译本、消歧索引及通知规则仍按已批准的方案执行。

修订落实到 009 的宿主及隔离夹具。保留首审清单 `candidate-sha256.tsv`，修订版单列 `candidate-x03-r1-sha256.tsv`。逐项处置及回归证据见 [009 X03 首审与实施修订](../009-process-integration/tasks.md#x03-首审与实施修订)。独立复审与 X04 待执行。

### X03 修订版独立复审

`code_review_entry_x` 对 detached 基准 `5105d46c56ee3b4ac01e556f29c5c03fe98785f9`、45 项修订清单给出 `PASS`。`.build/x-review/candidate-x03-r1-sha256.tsv` 的 SHA-256 为 `5B5934C1EC12137081576B6F861E77B351487A31D4B7D82FA01E2E70EBA51543`。复审核对就绪先到时的宿主真实准入判断、失败回收先到后的独立迟到转送和父夹具作业排空。首审及处置证据保留。

### X04 独立隔离验收

2026-12-27，`verify_entry_x` 对上述同一候选独立验收 AC-11，结论为 `PASS`。验前验后 45 项 SHA-256、候选改动路径、23 项 B04 原样文件及双方 X01 通过的技术文档匹配。证据相对候选内 `.build/x04/`。工具链、命令、退出码、进程结果及 Release 产物见 [009 X04](../009-process-integration/tasks.md#x04-独立隔离验收)。

| 检查 | 实测结果 |
| --- | --- |
| V0、V1 · 双语言双配置 | 缺省 `zh_CN` 与显式 `en` 新树各跑 Debug、Release。每组通过全量 115/115、资源 9/9、UI 3/3、VX 3/3，显式翻译校验各核对 17 条。构建、发现、分组与全量均退出 0。`Catalog.SourceAndDeployment` 与 `PlaceholderSyntax` 均通过。固定 Qt 前缀下独立 `lrelease -nounfinished -nocompress` 编译的 QM 与生成件字节相同。应用 QM 唯一生成者为 `motedeck_qm`，普通构建未调用 `lupdate`。生产 TS 前后 SHA-256 均为 `BF7E66B8000007F1D7F701F95AFD063BFF3D96EF9B0BA3872ACA91F04443B599`，UTC 修改时间一致。 |
| V1 · 单目标及共享部署 | 中文 `bin`、`tests`、`process` 和 `process-guard` 的配置目录各有两个原名 QM。应用 1,078 字节，摘要 `19E9E2E80D840060BD971E27491AB23DC88E7CD3661DBCC1FEA8A3468918D843`。Qt 文件 117,340 字节，摘要 `6B2368BDEA3C263B8C9AB21A436FB05CBC20964FB6ED52494B536C51E8E63533`，与 Qt 原件一致。英文对应目录无译本。`BUILD_TESTING=OFF` 的四个新树分别单建两语言的 Widget、Service，双配置首建、重建及显式校验均退出 0，未生成其他角色或测试产物。首建与重建后 EXE 和适用译本的摘要、时间一致。证据见 `single-*-proof.log`。 |
| V1-R · 副本维护与拒绝 | 只在合成源码副本执行维护。原 17 条及摘要、时间保持。加入头、C++、UI 各一项，恰增三项待译，补译后校验 20 项，`lconvert` 回读一致。截断 UI 时原始 `lupdate` 退出 0、报告错误并提取 17 条，显式检查和维护均退出 1，译稿保持，移除坏夹具后两者均退出 0。非法非 ASCII 占位符、活动长度变体各退出 1，停用长度变体保留 17 条且 QM 同字节，恢复后检查通过。证据见 `fixture-*.log` 与 `f/`。 |
| V2、V2-R K/P | `ExactKeys`、`StrippedComment`、`DeployedPath`、`DeployedPair`、`LongDirectory` 四组各 5/5。真实标准按钮、Core 菜单、生存期和诊断用例通过。中文现建取消按钮为“取消”，卸载后新建为 Cancel。本地安装目录、`b.exe`、Qt QM、应用 QM 分别实测 238、244、263、269 个 UTF-16 单元。真实子进程仅执行一个 `DeployedPair` 并退出 0，使用自身目录，忽略工作目录同名诱饵，英文两角色零读。盘符和 UNC 拼接断言通过。证据见 `*-kp.log`、`*-long-directory.log`、`*-resources.log` 及 `*-ui.log`。 |
| V2-R K · 源码副本键表 | 合成带注释词经显式维护、补译后校验 18 条。两配置真实生产加载器通过完整、仅缺 `tray-action`、恢复三轮。两角色各自单建生成同一双键私有表。改消歧译文后私有头和 EXE 摘要及时间更新，改普通译文后仅部署 QM 摘要变化。截断 TS 后单建翻译库在键表 XML 阶段退出 1，旧表未被用来完成构建，恢复后两配置翻译库与 18 条显式检查均退出 0。证据见 `f/matrix.log` 和同目录各命令日志。 |
| VX · 入口与消歧 | 实际槽验证桥、读取和回收，分别核对双准入条件、两种早停循环、受控失败及窗口真实销毁。正式 17 词的 `Open %1` 默认键按语言代入，缺失 `tray-action` 得到 `Open MoteDeck`。隔离 Service 的四份 QM 使用同一完整夹具键表，经实际槽、原注册器及独立 UTF-8 期待表核对双向缺键、`Pair` 兄弟项和 `Same` 的 `InstalledWithGaps / BadEntry`。实际进程状态和退出码见 [009 X04](../009-process-integration/tasks.md#x04-独立隔离验收)。 |

主仓同步复核与正式集成回归待执行。F02（含真实 UNC）、I01 资源日志、I02 桌面及原生托盘、I03 完整发布与干净机验收仍按对应任务追踪。

### 主工作区同步与提交边界

将 X04 已验候选同步到 `feature/client-architecture` 的 `6fb7549`。候选基准为 `5105d46`。同步前核对 X03 修订版清单的 43 项与 X04 更新的两份任务记录。候选两份任务记录的 SHA-256 前 12 位分别为 008 的 `8FAEF8F785FC` 和 009 的 `7093CEAAF4AA`。两处 CMake 以当前主工作区为基底接入 B、X，保留 007 F 的实体键分配测试和 012 A 的发现库及测试。源码、测试与文档的同步版本见 `.build/xm6/synchronized-sha256.tsv`。

| 提交顺序 | 可独立验证的范围 |
| --- | --- |
| 文档 | 008 三份文档及 009 任务清单，共 4 项，列在 `.build/xm6/00-documentation.tsv`。保留先前的 A04、B04、X03 和 X04 记录。 |
| 008 B · 翻译库与资源测试 | `.build/xm6/01-B-implementation.tsv` 列出 23 项 B04 原样文件和两处分步 CMake 版本。以 `6fb7549` 加本步文件构成可单独构建、可验收的库和资源测试版本。原 B04 的两个 004 入口留在历史独立副本。当前分支本步的生产入口沿用已验的 009 A，翻译会话通过资源和 UI 测试验证。 |
| X · 生产共用入口 | 以 B 步的翻译库为依赖。按 `.build/xm6/02-X-implementation.tsv` 在 B 步上独立提交 18 项，含两处相同 CMake 文件的 X 版本。这个边界把 B 的会话接入 009 A 生产入口与隔离启动夹具，按已通过的 X04 验证双准入、早停、回收和销毁。X 的正式入口验收需要 B 库。 |

从 `6fb7549` 归档生成的 B-only 树位于 `.build/xm6/b`。两处分步 CMake 补丁分别在 `6fb7549` 工作区和 B-only 树完成应用预检，版本与自查日志见 `.build/xm6/`。B-only 的独立验证、最终主工作区只读复核与全量回归另行记录。本次同步未操作暂存区或提交。

### 008 B 主工作区独立回归

2026-12-27，`verify_entry_x` 对 `6fb7549` 上的同步版本给出 `PASS`。`code_review_entry_x` 已独立复核通过。同版 `.build/xm6/synchronized-sha256.tsv` 的 SHA-256 为 `9536637C4F12F08335E1164C742548A67E47914D22102FEC3124B3AA034F93B3`。逐一核对 45 项同步文件、13 个已有改动及 008 B 独立归档的 717 个文件。核对 B 的 25 项、X 的 18 项及两个共用 CMake 文件的三版。以 `git -c core.autocrlf=false apply --no-index` 在隔离目录依次重放两份 CMake 补丁，产物摘要匹配。证据见 `.build/xm6-verify/identity-before.json`、`identity-after.json`。

| 008 验收范围 | 实测 |
| --- | --- |
| B-only · AC-04、AC-05、AC-09、AC-10 | 对 `.build/xm6/b` 配置两个新树，中文用缺省，英文显式 `-DMOTEDECK_DEFAULT_LANGUAGE=en`。中英文各 Debug、Release 的全量构建和 CTest 均退出 0，每组发现并通过 126/126，其中资源 9/9、UI 3/3、K/P 5/5、原进程 8/8、发现 10/10、配置 50/50。保留基线 117 个测试名。四个正式程序沿用 009 A 的入口工厂及依赖。 |
| V0–V2、V2-R · 正式工作区 | 两语言双配置的资源 9/9、UI 3/3、K/P 5/5 和显式校验各 17 条通过。验证实际标准取消按钮、Core 菜单取词、消歧、会话生存期及受控诊断。P 定向复跑报告安装目录和程序 238、244 个 UTF-16 单元，两个真实 QM 路径 263、269 个单元。中文精确读取并避开同名诱饵，英文零读。UNC 拼接通过。生产 TS 摘要及修改时间保持，普通构建未调用 `lupdate`。 |
| V1-R、K · 合成源码副本 | 重做提取、增加头/C++/UI 三项、补译和 `lconvert` 回读。坏 UI 的工具原始退出 0、报错并提取 17 条，显式检查及维护分别退出 1，原稿摘要和时间保持。非 ASCII 非法占位符和活动长度变体退出 1，停用长度变体保持 17 条及 QM，恢复通过。两配置真实调用验证完整、仅缺带注释项及恢复。改消歧词更新私有头及 EXE，改普通词仅更新 QM。截断 TS 按键表 XML 错误拒绝，恢复后两配置均通过。证据见 `.build/xm6-verify/fx/`。 |
| 单目标、部署与差额 · AC-02、AC-10 | 主仓 `BUILD_TESTING=OFF` 四个专用树分别单建两语言的 Widget、Service，双配置的首建、重建和 17 条显式校验均退出 0。中文两个原名 QM 总计 118,418 字节，应用独立编译、生成物及部署件字节匹配，Qt QM 与安装原件一致。B-only 中文部署于 `bin`、`tests`。最终 X 另部署至常规和观察子目录。英文无运行译本部署。单目标产物未生成另一角色及测试，重复构建后的摘要和时间一致。发布差额及逐角色导入见 [009 主工作区正式集成回归](../009-process-integration/tasks.md#009-x-主工作区正式集成回归)。 |

提交材料保留三步。文档六项见 `.build/xm6-verify/00-documentation-final.tsv`，含 008 三份文档及 001、002、009 对应任务记录。B 的 25 项和 X 的 18 项仍使用 `.build/xm6/01-B-implementation.tsv`、`02-X-implementation.tsv` 及对应的两个 CMake 补丁。两步 CMake 文件各使用本步摘要。提交尚未执行。

B 的语言加载、X 的共用入口已通过主工作区回归。C 的 QSS、F02 集中故障与真实 UNC、I01 资源日志、I02 桌面与原生托盘及 I03 完整发布与干净机继续在对应任务验收。

## C 的隔离实施与验收记录

以下记录来自 `.build/work-008c` 的 `5266f79 → 89255b3`。本节中的构建目录和原始证据路径相对该副本。

### C01 前置核对

`review_008` 的独立二审对 C 给出 `PASS`，基准 `e2f511f`，受审 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位依次为 `2DC2B0F94442`、`C98C854F27D2`、`3206E4A8FAFE`。R5 由 C1 的构造前参数处理覆盖，R6 由 C2 的活动调色板信号、实例提示色和平台实测边界覆盖，R7 通过将设计版本、实施清单和验证记录分列交付覆盖。D 保留受控结果及 I01 的真实接线前置。二审版本的 C 范围、C1–C3、V3 及 F03 契约适用于本轮。

实施输入为 B04 独立验证通过的 41 份 A/B 实施文件和随后获审的 008 文档，三份文档输入摘要前 12 位为 `FA19DFB2F997`、`BDA9C5BB26E6`、`CC80530E227E`。在基准 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498` 的 `.build/work-008c` 中与 B 副本逐字节核对。已验 Widget 入口存在 B 就绪后才建隐藏窗的接点。既有 `ResourceObserver` 支持三个样式类别、开始和终态及所需错误枚举。Qt 工具前缀检查、静态 `motedeck_ui` 与离屏 `motedeck_ui_tests` 均可沿用。对照旧 Tokens、CompactButton、CompactTextField、SelectionComboBox、CompactSwitch、NavButton、ChipGroup 和原字体配置，确认 C02 可在现有接点独立推进。共用入口和资源日志接线仍按 X、I01 各自任务推进。

### C02 实施交付清单

`implement_008c` 于 2026-12-27 在 `.build/work-008c` 完成实施自查。基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。源 B04 的 41 份实施文件及获批的 3 份文档已逐字节核对。本轮相对 B04 新增 13 份实施文件，更新 5 份共享实施文件和本页记录。其余 36 份 A/B 实施文件及 `spec.md`、`plan.md` 与输入摘要一致。共享文件增量为 rcc 检查及 UI 静态库接线、B 就绪后建窗前的主题初始化、离屏用例接线和测试入口。

| 相对 B04 的路径 | B04 SHA-256 | C02 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/CMakeLists.txt` | 23B6087070BD633DB51614AFD33C5B0E5E6441B50D89B604BC1AFE9B83DEED39 | FF2A6557B7FEC4828490128DE787E2066C63199E37A496BD40F4F9A940F1EA72 |
| `apps/windows/motedeck-cpp/cmake/Styles.cmake` | 新增 | BA509B71F8F12A447AA311978AF6829F33E7AA8B63B9A66CDFDC02B51BCC6317 |
| `apps/windows/motedeck-cpp/cmake/style_digests.h.in` | 新增 | 8C64DA7A66836720ED00D399C97EF546D2AFA534F5FFE29E533FC5F8640E7437 |
| `apps/windows/motedeck-cpp/resources/motedeck_styles.qrc` | 新增 | 7B2D7797E4FCDB2AB39A1A778DEA8691563697BA00CFE30E69BE00BD107C28B3 |
| `apps/windows/motedeck-cpp/resources/styles/common.qss` | 新增 | 05841B3856785B8A0EDED2953303938EEC3D48FF093044B5F5305255EA2ED470 |
| `apps/windows/motedeck-cpp/resources/styles/dark.qss` | 新增 | D2153F4A701D0A4053AE6328DFE2633BF1837C1CFE16F4B2DCDCC058DA270088 |
| `apps/windows/motedeck-cpp/resources/styles/light.qss` | 新增 | 1AC93EDC27F33D6D725F38B16AA7C2A2C923A6C5A690FB59D0E29071DBE4B59B |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | 6553D39FD35DA93B821DEF18F0C51FCDE71CD44FC74E68518460E0196FF0307F | 588837B154A82842698C533E8806AEC4B910A2D977F06E3F39119BC98A47E833 |
| `apps/windows/motedeck-cpp/src/app/widget_main.cpp` | 572244F942EE66EF360B35C852724617A8E216ADD31A8267CFF6F585A6DDF5AD | 35B50FA239E64D2142E3A2DC243D65439C33B6C43A4CD1E4971CE073FD40025D |
| `apps/windows/motedeck-cpp/src/ui/style_source.cpp` | 新增 | 23FAA2032CB86A1D67E675D3FEEAD9F7D4044F6A3FAC52A1CC16B67C9CB2FF01 |
| `apps/windows/motedeck-cpp/src/ui/style_source.h` | 新增 | C2D2DCE3F207CA57BBB96143C0577A6649475D627EB235621942BADBF58B8BC2 |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.cpp` | 新增 | BC7B33D0D63338E06B7BD858106C04D89345078597268A8C8CDFB55DA656132F |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.h` | 新增 | BAFC29F604B758FDEBD49EAC7061B94290883AA291B914035E729BAA76CA0660 |
| `apps/windows/motedeck-cpp/src/ui/widget_arguments.cpp` | 新增 | 55F31C3EC0453DECD80F5DAF7ACB85D6D8DE3A94BBF2046A8A535D32E9DF5C39 |
| `apps/windows/motedeck-cpp/src/ui/widget_arguments.h` | 新增 | 677E7C9872A0DE66BF8E734C0C6D4F3657DCEB52FD201298AFAA2DAF26D38A10 |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | C94C91EA2AF9C0FE2059C0B2847EF332A64697F7A29911E80DE000EE3E3ED6BE | FE77C07FF2113578E24763932452E8CFAC10D8B3DF92ADB6DA31A5F83E4E356A |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 新增 | 4115B1AED93BD2241E1FE12503358DC2823F80C259D2C36DB19E7A8FB9C7D6B4 |
| `apps/windows/motedeck-cpp/tests/ui_tests.cpp` | 90F6C85F594466DA31B3A524A518D4E218A4408553962DD53A965922FCA18A4F | B722C65F5133361E44B58C268125A9AD6F1D132933106ED20C8FB61DA94CD564 |

#### 实施自查记录

| AC | 方法与实际结果 |
| --- | --- |
| AC-06 | `ui.Theme.SystemAndOverrides` 通过。由真实应用信号模拟活动 Window 黑白色，验证阈值、缺省、0/1/2、非法值、显式模式记忆及重复幂等。已有与后建输入框提示色均随切换，焦点、选择文本及其他调色板角色保留，`AA_SetPalette` 保持未设置。 |
| AC-07 | `ui.Theme.ResourcesLinked`、`SharedControls`、`InteractionAndDisabledVoice` 通过。四组在 100 逻辑 DPI 的离屏记录均为 Segoe UI 正文字体和标题字体。中文实际核对已安装 YaHei 系列回退及有效字形。按 C3 核对窗体与控件填色、外框、下拉 28 px 选项、焦点、按下、选中、两向滚动条及禁用态。Tab、反向 Tab、鼠标、空格及快捷键覆盖禁用语音样例，动作计数 0，普通按钮正向动作计数 2。Qt 5.13.2 菜单委托的行高由共同 QSS 明确设置，离屏测试从 Windows Fonts 目录读取已安装系统字体。 |
| AC-08 | `ui.Theme.WidgetArguments`、`ResourcesLinked`、`KeepsCompleteStyleAndRetries` 通过。独立子进程在创建 QApplication 前验证四种参数形式、缺值、重复项及空格路径，外部诱饵样式未应用。首读缺失保持 Qt 默认，改动主题字节保持上一组完整样式和字体，同一请求恢复。三个内嵌别名可从离开源码目录的 Debug 和 Release 成品读取。逐文件搜索生产写入点，应用级 QSS 只由主题控制器设置，提示色只写 QLineEdit 实例。 |
| AC-09 | `SystemAndOverrides` 与 `KeepsCompleteStyleAndRetries` 的应用线程值记录验证三类别、起止顺序、资源错误、降级、单次恢复和重复请求无通知。无观察者时真实 Widget 和离屏样例均完成启动及清理。 |
| AC-10 | 在 `.build/c02-zh`、`.build/c02-en` 使用与 B04 一致的 CMake/CTest 3.24.2、VS 2022 v143 x64、MSVC 19.44.35214.0、SDK 10.0.26100.0、Qt 5.13.2 MSVC x64 及固定 GoogleTest v1.14.0。每配置运行 `cmake --build $build --config $mode --parallel 5`、单独 `--target motedeck_check_translations`、`ctest --test-dir $build -C $mode -N`、四组 CTest 和 `ctest --test-dir $build -C $mode --output-on-failure --no-tests=error`。中英文 Debug、Release 各发现并通过 22/22 项，core、buttons、resources、ui 分别为 3、1、9、9 项，四次显式核对 17 条译文。TS 摘要及 UTC 修改时间与 B04 一致。单独配置时令 `CMAKE_AUTORCC_EXECUTABLE` 指向同前缀 moc，配置拒绝该值，正常构建的 AUTORCC 元数据均指向受核对的同前缀 rcc。三份 QSS 均登记为 CMake 重配依赖。 |

V3 渲染和运行证据见两组构建目录的 `theme-<配置>.xml`、`ctest-<配置>*.log`、`translations-<配置>.log`，资源编译器拒绝记录见 `.build/c02-rcc-mismatch.log`。四个实际角色以 Windows 平台插件从隔离目录启动，中英文双配置共 16 次退出 0，最长 438 ms。导入、程序和 PDB 字节、外置 QM 及启动记录见 `.build/c02-artifacts/startup-dependents.tsv`。

Release 字节增量以同工具链 B04 的实测二进制为基准。Widget 导入 Qt Core、Gui、Widgets，Service、Receiver、Watchdog 各自直接导入 Qt Core。样式源文件共 11,657 字节，两语言的 rcc 资源数据、名称及目录数组共 2,393 字节，编入 Widget。开发工具、测试及 PDB 分列，动态 Qt 及其许可沿用 004/A04。

| 语言 | Widget 实测（相对 B04） | Service 实测（相对 B04） | Receiver、Watchdog 实测（相对 B04） | 共享外置 QM（相对 B04） |
| --- | ---: | ---: | ---: | ---: |
| zh_CN | 143,872（+38,912） | 98,816（+0） | 各 14,336（+0） | 118,418（+0） |
| en | 135,168（+39,424） | 90,624（+0） | 各 14,336（+0） | 0（+0） |

Release 首次链接沿用 Qt `qtmain.pdb` 的 LNK4099 警告。当前结论限 C02 实施自查。C03 独立代码审查和 C04 独立验证待执行。F03 的故障矩阵及系统实测、I01 真实日志、I02 桌面及遥控器、I03 发布分别待所属任务验收。

### C03 首轮代码审查与本轮设计处置

`code_review_008c` 于 2026-12-27 在 `.build/work-008c` 对首版 C02 静态审查，结论 `CHANGES_REQUIRED`。基准为 `e2f511f`，受审三份文档 SHA-256 前 12 位依次为 `FA19DFB2F997`、`BDA9C5BB26E6`、`C24AFB29AC15`。首版 18 项交付清单、B04 和 X 记录保留。上面的菜单委托及 22/22 结果只代表 C02 的实施自查。`t04a_design` 本轮仅修订 C 契约、任务和验证方法，当前代码未修订。下次独立复审需核对修订后的同版清单。

| 意见 | 首版差异 | 处置与待验项 |
| --- | --- | --- |
| C-R1 · AC-07 | `common.qss` 强制菜单弹出，改变滚动、定位、行内缩进与导航。实心三角取代原开口图形，三项初始高亮和有色像素不足以识别差异。 | C3.1、C02-R1、V3.1。普通列表委托、窗口内定位、实际滚动与浏览、提交取消及独立箭头对照。 |
| C-R2 · AC-07 | 两份主题把主按钮和反色按钮的焦点并入悬停或内部描边，默认描边、反色字重与原件不符。 | C3.2、C02-R2、V3.2。核对实际请求字重、外环、内部填色与几何、焦点及销毁。 |
| C-R3 · AC-06、AC-07 | `theme_tests.cpp` 仅一组完整对话框，跟随后先切固定才渲染，缺弹层操作、列表和复选框状态、深色主动交互证据。 | C02-R3、V3.3 及 V3.1–V3.2。两种用途与四组模式分别记录实测画面、交互和切换前后值。 |

C01-R 复审与 C02-R1 至 R3 实施记录见下方。C03 分项与合版复审、C04 同版验证待执行。F03 系统和 DPI 实测、I02 原页面及设备、X 共用入口不由本轮关闭。

### C01-R 独立复审记录

`review_008` 于 2026-12-27 对 C3.1、C3.2 和 V3.3 三项分别给出 `PASS`。获批 `spec.md`、`plan.md`、`tasks.md` 的 SHA-256 前 12 位依次为 `E3FB7AE97A88`、`F04CBFBB5A75`、`9CCAAB4074A7`。基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。首版 C02 的 18 项实施文件在原交付清单下逐字节核对。分项均留在 `.build/work-008c`，以下清单以前一实际叠加版本为起点。

### C02-R1 实施交付

实施者 `implement_008c`。分项文件快照及摘要在 `.build/c02r-versions/r1/`。

交付 `SelectionComboBox`、普通列表委托、窗口客户区内弹出几何及 16 px 开口箭头。默认样式失败保留首次原生委托，恢复后的首次打开启用专用路径。独立构建 UI 测试，中英文 Debug、Release 分别运行 `ctest -R '^ui.Theme.(ComboPopup|SharedControls)$' --output-on-failure --no-tests=error`，各 2/2。3、12、30 项及显式四行验证行高、窗口边界和滚动。浏览、Esc、外部点击取消及点击禁用行的两种信号增量均为 0。Return 与鼠标确认不同有效项分别使两种计数各增加 1。实测无原生叠加箭头，包含字面 & 的选项文字裁片通过独立参考。记录见 `.build/c02-{zh,en}/r1-ctest-<配置>.log`。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/resources/styles/common.qss` | 05841B3856785B8A0EDED2953303938EEC3D48FF093044B5F5305255EA2ED470 | 3DD9EC68916303A97DA9FC7FD5796920518FF85B8C49985B1F10E86B0C896EBA |
| `apps/windows/motedeck-cpp/resources/styles/dark.qss` | D2153F4A701D0A4053AE6328DFE2633BF1837C1CFE16F4B2DCDCC058DA270088 | 98F2ABA6BFE201B12E1CD23B37D0521C3DD7D983532E2C168112E0ADDE493ACB |
| `apps/windows/motedeck-cpp/resources/styles/light.qss` | 1AC93EDC27F33D6D725F38B16AA7C2A2C923A6C5A690FB59D0E29071DBE4B59B | 2D2C2CBB68535F7E14788A96E034D5DC7B6094D07026D12708CD59EFA7E3AF54 |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | 588837B154A82842698C533E8806AEC4B910A2D977F06E3F39119BC98A47E833 | EB7F172A48F37E8204D7E0F03BAD0D496A50D18DC09B617A43DAAD8A68EB455E |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.cpp` | 新增 | 66992B0DCEC954C7CCB7E3F0A67B02F6543E7A1593C09679671B2296F2B88F99 |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.h` | 新增 | 1253970329E67B78D3372119D82867D5C455EC3F8BD2319C9E7D42468DD96C27 |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 4115B1AED93BD2241E1FE12503358DC2823F80C259D2C36DB19E7A8FB9C7D6B4 | 91424996C44B2237F78E88FCEB5F8872A1599A8E1E695C787CDB0E1FB0496C95 |

### C02-R2 实施交付

实施者 `implement_008c`。分项文件快照及摘要在 `.build/c02r-versions/r2-corrected/`。

按用途修复 Qt 5 字重并以共享 QFrame 显示独立外环。V3.3 首轮发现普通零内距布局容器截掉外环，按 C3.2 回到 R2，保留顶层客户区、实际滚动视口与祖先显式蒙版裁切，并在本分项增加普通容器和滚动视口回归。独立构建 UI 测试，中英文 Debug、Release 分别运行 `ctest -R '^ui.Theme.(ButtonFocus|InteractionAndDisabledVoice)$' --output-on-failure --no-tests=error`，各 2/2。实际取样核对四边外环、正常填色和边线、焦点叠加悬停及键盘按下、焦点或窗口迁移、滚动后复现和销毁清理。记录见 `.build/c02-{zh,en}/r2-ctest-<配置>.log`。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/resources/styles/common.qss` | 3DD9EC68916303A97DA9FC7FD5796920518FF85B8C49985B1F10E86B0C896EBA | 995822CD68BF8E5B2DEDDF7E63201508D8F64D3019AC1B3E8503245C5113EE21 |
| `apps/windows/motedeck-cpp/resources/styles/dark.qss` | 98F2ABA6BFE201B12E1CD23B37D0521C3DD7D983532E2C168112E0ADDE493ACB | 60B2351EA0794118B499F8BD895DC5B60D8BF927F63D693EDAF963B505685BC9 |
| `apps/windows/motedeck-cpp/resources/styles/light.qss` | 2D2C2CBB68535F7E14788A96E034D5DC7B6094D07026D12708CD59EFA7E3AF54 | 6CF6A61EAC29019EE534E0897793D28A9A37F4D8EBD2C825A334ACB68B4C225F |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.cpp` | BC7B33D0D63338E06B7BD858106C04D89345078597268A8C8CDFB55DA656132F | A3E2736B88E261FFD8DD184050B6A7980DF0C5B322873AE819A24CB894A71CA1 |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.h` | BAFC29F604B758FDEBD49EAC7061B94290883AA291B914035E729BAA76CA0660 | FBF05FB354C4794AFEC5BA71C249E494A9B83C8CA2AC6AD4DC208DA6273EEFCB |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 91424996C44B2237F78E88FCEB5F8872A1599A8E1E695C787CDB0E1FB0496C95 | 3E9B89774D45E0A6349216E891956530DE5CA0279886CC7D9B3B31C0F3A49C55 |

### C02-R3 实施交付

实施者 `implement_008c`。分项文件快照及摘要在 `.build/c02r-versions/r3/`。

主夹具为 QMainWindow，独立 QDialog 在样式生效后建立，两者复用相同用途控件。各语言、配置和用途独立验证跟随浅、跟随深、固定浅、固定深。每格使用真实信号、鼠标及键盘，留存实际渲染颜色和采样区域、边界、平台字重、下拉浏览提交、列表选中与禁用、复选框指示器、两向滚动条、输入选择和语音动作计数。主题往返及恢复跟随前后核对同一实例状态及持续动作计数。运行全量中的 `ui.Theme.SharedControls`、`ui.Theme.InteractionAndDisabledVoice`，同时用 `--gtest_filter=Theme.* --gtest_output=xml:<路径>` 留存 32 格结果。证据为 `.build/c02-{zh,en}/r-theme-<配置>.xml` 和 `.build/c02r-artifacts/render-matrix.tsv`。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | FE77C07FF2113578E24763932452E8CFAC10D8B3DF92ADB6DA31A5F83E4E356A | 9616E9265031100E72A3DAF4012CDC16D1FA59BD08EA162F1182C58DCA97F429 |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 3E9B89774D45E0A6349216E891956530DE5CA0279886CC7D9B3B31C0F3A49C55 | 556630819B64190F7B9C0E8DB0E300EEB87607D34E58CCD0B3B0D2E50E581117 |


### C02-R 合版交付

相对首版 C02 共 10 份实施增量，整项 C 相对 B04 共 20 份。以下为相对首版的逐文件摘要，包含三个分项的合版结果。首版及 B04 实施文件的完整对照随 `.build/c02r-artifacts/delivery.json` 交付。各分项保留自己的源快照和构建证据。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/resources/styles/common.qss` | 05841B3856785B8A0EDED2953303938EEC3D48FF093044B5F5305255EA2ED470 | 995822CD68BF8E5B2DEDDF7E63201508D8F64D3019AC1B3E8503245C5113EE21 |
| `apps/windows/motedeck-cpp/resources/styles/dark.qss` | D2153F4A701D0A4053AE6328DFE2633BF1837C1CFE16F4B2DCDCC058DA270088 | 60B2351EA0794118B499F8BD895DC5B60D8BF927F63D693EDAF963B505685BC9 |
| `apps/windows/motedeck-cpp/resources/styles/light.qss` | 1AC93EDC27F33D6D725F38B16AA7C2A2C923A6C5A690FB59D0E29071DBE4B59B | 6CF6A61EAC29019EE534E0897793D28A9A37F4D8EBD2C825A334ACB68B4C225F |
| `apps/windows/motedeck-cpp/src/CMakeLists.txt` | 588837B154A82842698C533E8806AEC4B910A2D977F06E3F39119BC98A47E833 | EB7F172A48F37E8204D7E0F03BAD0D496A50D18DC09B617A43DAAD8A68EB455E |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.cpp` | 新增 | 66992B0DCEC954C7CCB7E3F0A67B02F6543E7A1593C09679671B2296F2B88F99 |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.h` | 新增 | 1253970329E67B78D3372119D82867D5C455EC3F8BD2319C9E7D42468DD96C27 |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.cpp` | BC7B33D0D63338E06B7BD858106C04D89345078597268A8C8CDFB55DA656132F | A3E2736B88E261FFD8DD184050B6A7980DF0C5B322873AE819A24CB894A71CA1 |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.h` | BAFC29F604B758FDEBD49EAC7061B94290883AA291B914035E729BAA76CA0660 | FBF05FB354C4794AFEC5BA71C249E494A9B83C8CA2AC6AD4DC208DA6273EEFCB |
| `apps/windows/motedeck-cpp/tests/CMakeLists.txt` | FE77C07FF2113578E24763932452E8CFAC10D8B3DF92ADB6DA31A5F83E4E356A | 9616E9265031100E72A3DAF4012CDC16D1FA59BD08EA162F1182C58DCA97F429 |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 4115B1AED93BD2241E1FE12503358DC2823F80C259D2C36DB19E7A8FB9C7D6B4 | 556630819B64190F7B9C0E8DB0E300EEB87607D34E58CCD0B3B0D2E50E581117 |

合版用 `.build/c02r-selfcheck.ps1 -Language zh` 及 `-Language en`，中英文 Debug、Release 分别运行全量构建、显式译文检查、CTest 发现和四分组及全量 CTest。各组通过 24/24 项，core、buttons、resources、ui 分别为 3、1、9、11 项。四次译文完整性核对均为 17 项，TS 文件摘要和时间与 B04 同版。正常构建使用既有 Qt 5.13.2、VS 2022 v143 x64 和固定 GoogleTest，工具、许可与运行时依赖沿用首版。生产样式的写入点仍为 ThemeController 的应用级 QSS，控件专用绘制仅用于准许的箭头及选项文字。四程序共 16 次 Windows 隔离启动退出 0，导入及 Release 文件记录见 `.build/c02r-artifacts/startup-dependents.tsv`。

| 语言 | Widget Release | 相对 B04 | 相对首版 C02 | Service / Receiver / Watchdog | 外置 QM |
| --- | ---: | ---: | ---: | --- | ---: |
| zh_CN | 151,552 | +46,592 | +7,680 | 98,816 / 14,336 / 14,336 | 118,418 |
| en | 141,824 | +46,080 | +6,656 | 90,624 / 14,336 / 14,336 | 0 |

Widget 直接导入 Qt Core、Gui、Widgets，三个后台程序只直接导入 Qt Core。三份 QSS 源共 11,977 字节，两语言 Release 内嵌资源数据、名称和目录数组共 2,526 字节，外置文件清单见上表。首轮 Qt `qtmain.pdb` 的 LNK4099 属工具链符号警告。C03 与 C04 的独立结论仍待执行。

### C03 分项与合版复审意见

`code_review_008c` 对中间交审版本 `E3FB7AE97A88 / F04CBFBB5A75 / 56FB447DC9D7` 的 R1、R2、R3 及合版给出 `CHANGES_REQUIRED`。该版机器清单摘要前 12 位为 `DBA7F5B7E789`。本次复审意见和修正如下。

| 项目 | 复审意见 | 本轮归属 |
| --- | --- | --- |
| R1 · AC-07 | 首次适配丢失根、列及标准高亮信号。仅保留 ItemIsEnabled 的不可选行可能被 Return 提交。 | C3.1.1、C3.1.2、C3.1.6 |
| R2 · AC-07 | 同窗口较高的遮挡面板会被外环透出，显隐和层级改变未触发相应裁切。 | C3.2 |
| R3 · AC-06、AC-07 | 独立列表文字、复选框文字和图形差分不足，各格外部点击取消未测试。 | V3.3 |

### C02-R 换版实施清单

`implement_008c` 在 `.build/work-008c` 依次验证下列三份增量，基准仍为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。复审旧版及其三个分项的历史记录保留。每份实现清单从实际前一步叠加，方案及验收标准沿用已通过的 C01-R 版本。

#### R1 换版增量

保留原生选中模型及 Qt 自身的 highlighted 信号，切换 QListView 时恢复根节点和可见列。模型含树根、两列、不可选和禁用行，实际显示、鼠标和键盘浏览、模式切换、有效提交及模型重换均有回归。不可选行的鼠标浏览和点击无高亮或提交，方向键跳过；正在浏览的行失去可选标记后，Return 不产生激活或值变更。各配置单建 UI 目标后运行 `ctest -R "^ui.Theme.Combo"`，2/2。证据见 `.build/c02-{zh,en}/rr1-<配置>.log`。

对应快照与摘要位于 `.build/c02r-versions/rr1/`。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.cpp` | 66992B0DCEC954C7CCB7E3F0A67B02F6543E7A1593C09679671B2296F2B88F99 | D5B0E0B362D29D7F1F57B49D979ABECBD81246759425F9380B2C3899BE0BDC74 |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 556630819B64190F7B9C0E8DB0E300EEB87607D34E58CCD0B3B0D2E50E581117 | C7E02144CCF8ADBC217F8B60A6BF18CB43B8C49B5543C443EF9E4E07CF401CEB |

#### R2 换版增量

焦点框仍是顶层客户区内的透明 QFrame。窗口内较高分支按原堆叠覆盖，嵌套分支按几何和蒙版裁切。遮盖面板显示、隐藏、移动、缩放、降层和升层经过像素验证，同一按钮保持焦点。原先的普通零内距容器外扩、滚动视口裁切和跨窗口销毁回归继续通过。各配置单建 UI 目标后运行 `ctest -R "^ui.Theme.ButtonFocus"`，2/2。证据见 `.build/c02-{zh,en}/rr2-<配置>.log`。

对应快照与摘要位于 `.build/c02r-versions/rr2/`。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.cpp` | A3E2736B88E261FFD8DD184050B6A7980DF0C5B322873AE819A24CB894A71CA1 | 68CAC1692C951FB253008873CC8CD00FEB08534B99F331A48A1B8F9374162F56 |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | C7E02144CCF8ADBC217F8B60A6BF18CB43B8C49B5543C443EF9E4E07CF401CEB | 5BE5BC602A984279E71FA8A8C5C073F262D9C2F6F30E8675D2EFE6A248C53D17 |

#### R3 换版增量

在两用途四模式逐格记录独立列表正常、悬停、选中失焦、禁用的文字区域。用独立绘制的字形和主题墨色作参考，剔除焦点轮廓及纯背景。逐格取复选框六种文字样本，并保留未勾选到勾选、勾选到禁用的指示区像素差。展开浏览后，经实际弹层收到外部点击而取消，两种提交信号增量均为 0，重开保持已提交项。每种配置的合版 UI 分组和 `--gtest_filter=Theme.* --gtest_output=xml:<路径>` 形成 32 格证据，见 `.build/c02r-review2/render-matrix.tsv`。

对应快照与摘要位于 `.build/c02r-versions/rr3/`。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 5BE5BC602A984279E71FA8A8C5C073F262D9C2F6F30E8675D2EFE6A248C53D17 | 45B092651D60E49402538000E20F18A6F9E6514F6F3251345EE84A1D55FF7ADB |

#### 换版合版与自查

相对 C03 上一交审版修改 3 份实施文件。整项 C 相对 B04 的 20 份文件和全部分项摘要见 `.build/c02r-review2/delivery.json`。

| 路径 | 上一步 SHA-256 | 本步 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.cpp` | 66992B0DCEC954C7CCB7E3F0A67B02F6543E7A1593C09679671B2296F2B88F99 | D5B0E0B362D29D7F1F57B49D979ABECBD81246759425F9380B2C3899BE0BDC74 |
| `apps/windows/motedeck-cpp/src/ui/theme_controller.cpp` | A3E2736B88E261FFD8DD184050B6A7980DF0C5B322873AE819A24CB894A71CA1 | 68CAC1692C951FB253008873CC8CD00FEB08534B99F331A48A1B8F9374162F56 |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 556630819B64190F7B9C0E8DB0E300EEB87607D34E58CCD0B3B0D2E50E581117 | 45B092651D60E49402538000E20F18A6F9E6514F6F3251345EE84A1D55FF7ADB |

合版在原隔离构建目录执行 `.build/c02rr-selfcheck.ps1 -Language zh` 及 `-Language en`。中英文 Debug、Release 四组分别完成全量构建、翻译完整性、CTest 发现、四分组及全量检查，各组 26/26。core、buttons、resources、ui 分别为 3、1、9、13。显式译文各核对 17 项，TS 摘要与修改时间和 B04 一致。日志与逐格 GTest XML 在 `.build/c02-{zh,en}/rr-*`。

四程序 Windows 隔离启动共 16 次退出 0，最长 287 ms。Widget 导入 Qt Core、Gui、Widgets，三个后台程序仅直接导入 Qt Core。实测体积以同工具链为准，后台程序字节、外置 QM、PDB 和导入详情见 `.build/c02r-review2/startup-dependents.tsv`。三份 QSS 共 11,977 字节，Release 内嵌资源数据、名称和目录数组合计 2,526 字节。

| 语言 | Widget Release 字节 | 相对 B04 | 相对上一 C03 交审版 | 外置 QM 字节 |
| --- | ---: | ---: | ---: | ---: |
| zh_CN | 153,600 | +48,640 | +2,048 | 118,418 |
| en | 144,896 | +49,152 | +3,072 | 0 |

本节为实施自查及交审版本记录。C03 分项与合版复审、C04 独立验证待执行。

### C03 三审与 R1 收起选择修正

`code_review_008c` 三审版本为 `E3FB7AE97A88 / F04CBFBB5A75 / 7B94D88DF292`，原机器清单摘要前 12 位为 `E01C4EB5C4CD`。R2、R3 结论为 `PASS`，R1 及合版为 `CHANGES_REQUIRED`。展开态可选性、模型根列和浏览信号已通过该轮检查。R1 的剩余问题是 Qt 5.13.2 在收起状态下仅凭 ItemIsEnabled 即可经方向键、Home、End、允许滚动时的滚轮和键入查找提交行。

`implement_008c` 按 C3.1 在已启用共享主题的普通下拉中收紧用户输入的提交条件。方向、Home、End、PageUp、PageDown 和平台允许的滚轮按原方向跳过不可选或禁用行。键入前缀和输入法提交在模型根及可见列内查找可选项。没有候选时保留当前值，激活和值变更均为零。Qt 仍负责原生展开、Qt 视图浏览信号及配置更新产生的值变更信号。首次样式失败仍按 Qt 原生路径。R2 实施和 R3 矩阵断言以三审通过版作为基准。

#### 本轮 R1 增量与合版

相对三审输入仅更新以下 3 项。分项快照在 `.build/c02r-versions/rc1/`。整项 C 相对 B04 仍为 20 项，完整换版清单见 `.build/c02r-review3/delivery.json`。

| 路径 | 三审输入 SHA-256 | 本轮实施 SHA-256 |
| --- | --- | --- |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.cpp` | D5B0E0B362D29D7F1F57B49D979ABECBD81246759425F9380B2C3899BE0BDC74 | A80DF5B655387DF8341D2E93FCF60BE3280364B59643323EC0F37709AC0FA243 |
| `apps/windows/motedeck-cpp/src/ui/selection_combo_box.h` | 1253970329E67B78D3372119D82867D5C455EC3F8BD2319C9E7D42468DD96C27 | 9AFCFBE6B1CEC52170384C94AEE23E1952C24F023122AAFFCD031562ECD7A7AF |
| `apps/windows/motedeck-cpp/tests/theme_tests.cpp` | 45B092651D60E49402538000E20F18A6F9E6514F6F3251345EE84A1D55FF7ADB | CB7AB7206C689F4845E55D9D2DA0C552B4C295273187E20798099D452AFDF94B |

`ComboClosedSelection` 在中文 Debug 复现收起后 Down 误选中仅启用而不可选的行，原始结果见 `.build/c02r-review3/repro.log`。修正后检查正反向键、一页切换、两端、滚轮开关及方向、展开后的键入浏览、收起前缀匹配、输入法提交、无可选项和首次主题回退。有效提交恰有一次激活和值变更，负向路径无提交信号。保留 Qt 5 的激活索引和文本两种载荷。中英文 Debug、Release 的 `ctest -R '^ui.Theme.Combo'` 各通过 3/3。

用 `.build/c02rc-selfcheck.ps1 -Language zh` 及 `-Language en` 完成四组构建、译文完整性、CTest 分组和全量测试，各组通过 27/27 项。core、buttons、resources、ui 分别为 3、1、9、14 项，四次显式检查均核对 17 条译文。TS 内容和修改时间沿用 B04。32 格渲染和操作证据见 `.build/c02r-review3/render-matrix.tsv`，原始日志和 XML 位于 `.build/c02-{zh,en}/rc-*`。

四程序 Windows 隔离启动共 16 次退出 0，最长 425 ms。直接 Qt 导入、后台程序、外置 QM、PDB 及启动证据见 `.build/c02r-review3/startup-dependents.tsv`。以下体积以同工具链 B04 及三审输入为基准。

| 语言 | Widget Release 字节 | 相对 B04 | 相对三审输入 | 外置 QM 字节 |
| --- | ---: | ---: | ---: | ---: |
| zh_CN | 153,600 | +48,640 | +0 | 118,418 |
| en | 144,896 | +49,152 | +0 | 0 |

本节为 R1 实施自查记录。R1 和合版 C03 换版复审及 C04 独立验证待执行。

### C03 四审与 C04 独立验证

2026-12-27，基准为 `e2f511f32e4fd6a2a5dc48b344101ff88b6f9498`。最终交审的 `spec.md`、`plan.md`、`tasks.md` SHA-256 前 12 位为 `E3FB7AE97A88 / F04CBFBB5A75 / 21C8F505F577`，机器交付清单 SHA-256 前 12 位为 `A7384978EBD5`。按 `code_review_008c` 四审交接，R2 与 R3 三审均为 `PASS`。四审核对 R1 的三份改动，确认收起态各导航路径及无有效候选时的保护，R1 与合版均为 `PASS`，可进入 C04。

`verify_008c` 逐字节复核交付清单中的 B04 41 份实施输入、相对 B04 的 C 20 份增量及 `rr1 → rr2 → rr3 → rc1` 各步的变更归属和摘要。R1 用最终 `rc1` 快照，R2 用三审通过的 `rr2`，R3 用三审通过的 `rr3`，合版从四审通过的副本另取同摘要源码。每项使用自己的源副本及两棵全新构建树。最后另建 B04 的两个 Release 基准，供逐程序体积比对。四项独立验证均为 `PASS`。主仓集成回归另行验收。[交付机器清单](../../.build/work-008c/.build/c02r-review3/delivery.json) · [输入复核](../../.build/work-008c/.build/vc/preflight.txt) · [独立快照清单](../../.build/work-008c/.build/vc/snapshots.json)

使用 CMake/CTest 3.24.2、VS 2022 x64 v143（MSVC 19.44.35214.0）、Windows SDK 10.0.26100.0、同一前缀的 Qt MSVC x64 和 moc、rcc、lupdate、lrelease 5.13.2，以及 SHA-256 匹配的 GoogleTest v1.14.0 本地归档。Windows 宿主为 11 中文版 Build 22631。每种组合运行 `cmake --build $build --config $mode --parallel 3 --verbose`、显式 `--target motedeck_check_translations --verbose`、`ctest --test-dir $build -C $mode -N`、四分组和全量 CTest，执行命令均用 `--output-on-failure --no-tests=error`。中文树用默认值，英文树显式指定 `en`。以下各数量为每语言、每配置单独执行结果，显式译文检查各通过 17 项，无跳过或超时。普通构建与校验、测试前后，受审 TS 的摘要和 UTC 修改时间一致。

| 版本与范围 | CTest 专项筛选 | 中文 Debug / Release | 英文 Debug / Release |
| --- | --- | --- | --- |
| R1 · V3.1 | `^ui[.]Theme[.]Combo` | 专项 3/3，全量 27/27 | 专项 3/3，全量 27/27 |
| R2 · V3.2 | `^ui[.]Theme[.](ButtonFocus\|InteractionAndDisabledVoice)` | 专项 3/3，全量 26/26 | 专项 3/3，全量 26/26 |
| R3 · V3.3 | `^ui[.]Theme[.](SharedControls\|InteractionAndDisabledVoice)$` | 专项 2/2，全量 26/26 | 专项 2/2，全量 26/26 |
| 合版 · V0、V1、V2、V3 | 分组 core / buttons / resources / ui | 分组 3 / 1 / 9 / 14，全量 27/27 | 分组 3 / 1 / 9 / 14，全量 27/27 |

分项和合版的命令、构建图、配置日志、分组、全量 CTest XML 及渲染原始 XML 位于 `.build/vc/{r1,r2,r3,all}/{z,e}-logs/`。V1 另在两棵全新中文树分别单独构建 Widget、Service，两者均确认另一可执行程序尚未生成、共享 QM 单一生成规则及重复构建字节一致。中文 bin、tests 部署的两份 QM 与各自原件逐字节相同，英文运行目录无中文 QM。维护副本的显式更新保持原 17 项，合成头文件、C++ 和 UI 各独立提取一条，补译后 Debug、Release 均校验通过 20 项。V2/V2-R 在合版重跑资源会话、诊断、真实标准取消按钮、消歧词、长目录子进程测试，在进程区域模拟下均通过。[V1 单目标和维护证据](../../.build/work-008c/.build/vc/v1) · [合版中文日志](../../.build/work-008c/.build/vc/all/z-logs) · [合版英文日志](../../.build/work-008c/.build/vc/all/e-logs)

| AC | C04 实际结果 |
| --- | --- |
| AC-06 | `SystemAndOverrides` 经实际 `paletteChanged` 信号接线验证阈值、缺省及非法输入、显式模式和恢复跟随。每个夹具在请求 0 下分别以白、黑活动色实际渲染，随后在请求 1、2 下输入相反活动色并渲染。切换保持同实例的输入、选择、焦点、下拉、列表、勾选、滚动和启用状态，既有及新建输入的提示色更新。 |
| AC-07 | `ComboPopup`、`ComboModelAndHighlights`、`ComboClosedSelection` 检查开口箭头和实际行、正反向浏览、弹层定位、显式行数、滚动、根列、收起态输入和禁用/不可选项；浏览及取消零提交，确认各产生一次激活与值变更。通过 `ButtonFocus`、`ButtonFocusOcclusion` 核对字重、焦点外扩及空隙、按钮内部几何与边色、视口、遮挡和清理。R3 与合版均用 `Theme.*` 重跑，分别收集 32 格实际像素、采样区、文字图形、状态和计数。逐格比对原版 Tokens、按钮和下拉的样式依据，复核 100 逻辑 DPI、DPR 1、Segoe UI 字体及中文回退字形、主窗与独立弹窗、两向滚动条、下拉外点取消、禁用语音动作数 0。 |
| AC-08 | `WidgetArguments` 子进程、`ResourcesLinked`、`KeepsCompleteStyleAndRetries` 验证参数保留/剔除、三资源别名、首次公共表缺失保留 Qt 默认、深色表损坏时保留完整浅色与字体、同一请求恢复。源树样式写入点为 `ThemeController` 的应用级 QSS，调色板写入仅限 QLineEdit 实例。独立树将 rcc 指定为同前缀 moc 时配置明确拒绝，退出 1。正常树的 AUTORCC 元数据指向同前缀 rcc。 |
| AC-09 | `SystemAndOverrides`、`KeepsCompleteStyleAndRetries` 记录器在应用线程捕获三类样式的开始与单条终态。缺失、损坏、降级、恢复均可从资源和错误码识别，重复成功模式无新增通知。真实 Widget 无观察者的正常启动和清理通过。I01 验收接入 005 的实际日志及导出隐私。 |
| AC-10 | 全部 16 组构建和 CTest 通过。各阶段四个程序在两语言双配置中于隔离目录隐藏启动并退出 0，共 64 次，最长 333 ms。Widget 实际加载 Windows QPA 插件，直接导入 Qt Core、Gui、Widgets；三后台程序仅直接导入 Qt Core。目标图和文件清单仅 Widget 链接 UI，Receiver、Watchdog 无资源接入，GoogleTest、开发工具、外置 QSS、Python、QML、语音库均不进入四程序。四个 Release 程序均生成 PDB。三份 QSS 源 11,977 字节，两语言 Release 的 rcc 资源数据、名称和目录数组各合计 2,526 字节。 |

32 格证据各含两语言 × 双配置 × 两个独立窗口 × 跟随浅、跟随深、固定浅、固定深。记录取自本轮新树实际渲染，每格独立操作。按压、勾选、选中、取消、回到已提交值和滚动均有状态及像素证据，离屏夹具和隐藏启动分别留证。[R3 离屏矩阵](../../.build/work-008c/.build/vc/r3-render-matrix.tsv) · [合版离屏矩阵](../../.build/work-008c/.build/vc/all-render-matrix.tsv) · [rcc 误配拒绝](../../.build/work-008c/.build/vc/rcc-reject.log)

| 语言 | Widget Release 字节 | 相对本轮 B04 增量 | Service / Receiver / Watchdog 字节 | 共享 QM 字节 |
| --- | ---: | ---: | --- | ---: |
| zh_CN | 153,600 | +48,640 | 98,816 / 14,336 / 14,336 | 118,418 |
| en | 144,896 | +49,152 | 90,624 / 14,336 / 14,336 | 0 |

三后台程序和共享 QM 相对 B04 无体积增量，PDB 与检查器不计入运行体积。Release 链接记录 B04 同样出现的 Qt `qtmain.pdb` LNK4099，UI 测试编译记录 MSVC 标准库迭代器 C4996。各构建均退出 0。[合版启动、依赖和字节](../../.build/work-008c/.build/vc/all-startup-dependents.tsv) · [R1 启动](../../.build/work-008c/.build/vc/r1-startup-dependents.tsv) · [R2 启动](../../.build/work-008c/.build/vc/r2-startup-dependents.tsv) · [R3 启动](../../.build/work-008c/.build/vc/r3-startup-dependents.tsv)

V4 第二阶段集中故障和 Windows 真实主题切换、100%/125%/150% 多 DPI 桌面验证待 F03。用户桌面的原版同状态对照、托盘、真实页面和遥控器按键或断连为 I02 待实测。X/009 共用入口、I01 真实日志、I03 关闭测试与发布干净机由所属任务验收。C04 验证范围为阶段一离屏通用控件与真实 Windows 隐藏骨架入口。

## C 主工作区方案审查与实施交接

`ui_gate_audit` 已对主工作区基准 `cdeb765` 的 008 C 接线范围给出独立方案审查 `PASS`。直接前置为已通过的 [002 T01](../002-client-architecture/tasks.md#t01t03--工程进程基础与配置)、本页 B04 和 [009 X](../009-process-integration/tasks.md#009-x-主工作区正式集成回归)。核对本 [方案 X 与 C1](plan.md#c1-资源和应用接口)、[009 的入口和 X](../009-process-integration/plan.md#7-x--008-b-与-009-a-的共用入口--ac-01ac-02ac-10ac-11)及隔离版 V0。获批接线在现共用入口的保护内、构造 QApplication 前准备 WidgetArguments，原资源准入后应用缺省主题再建窗，先销毁窗口和主题再回到原译者释放路径。原 009 的入口与测试先前成果沿用。此记录为方案审查，主工作区同版代码审查与独立回归分别留待 C03、C04。

### C02 主工作区实施自查

2026-12-27，以 `cdeb765d68f3d0b263cb619fc6122c5227ced6ff` 为主工作区基准，先同步已批准的 C 条款与隔离验收记录，再接入 `5266f79 → 89255b3` 的 20 份生产、构建和测试文件。其中 17 份与独立验证版本逐字节一致。其余三份为 `src/CMakeLists.txt`、`tests/CMakeLists.txt` 的累计目标接线及 `src/app/widget_main.cpp` 的共用入口接线。正式及隔离 Widget 继续使用同一入口对象。入口在 `runEntry` 的保护内过滤参数，资源准入后应用缺省主题再建隐藏窗，并按窗口、主题、译者顺序释放。`makeWidgetQuery` 和 `Idle` 继续使用 009 的路径，正常停止由共用宿主发起。共 23 项工作区文件，暂存区为空。[实施文件及前后摘要](../../.build/c02-main-selfcheck/implementation.tsv) · [批准条款同步清单](../../.build/c02-main-selfcheck/approved-documents.tsv) · [交审版本摘要](../../.build/c02-main-selfcheck/identity-final.tsv)

用 CMake/CTest 3.24.2、VS 2022 x64 v143、MSVC 19.44.35214.0、Windows SDK 10.0.26100.0、Qt 5.13.2 和固定 GoogleTest 1.14.0 本地归档，在新建中文缺省树和英文显式树构建 Debug、Release。逐配置运行全量构建、显式翻译检查、CTest 发现、分组、V3 定向项、VX、K/P 和全量测试。使用 `--output-on-failure --no-tests=error` 并保留 CTest XML。K/P 初次筛选少了 `TranslationSession` 套件名，修正自查命令后五项均实际执行，初次日志随证据保存。[构建与自查命令](../../.build/c02-main-selfcheck/run-selfcheck.ps1) · [四组合汇总](../../.build/c02-main-selfcheck/regressions.tsv)

| 验收范围 | 四组合实施自查实测 |
| --- | --- |
| V0 · 构建、发现和全量 | 每组合发现并通过 147/147，core 23/23、buttons 1/1、resources 9/9、UI 14/14、process 18/18、diagnostics 22/22、config 50/50、discovery 10/10。无失败、跳过或超时。 |
| V1、V2、V2-R | 每组合显式校验 17 条，原 TS 摘要和 UTC 修改时间一致。K/P 专项 5/5。同配置的中文应用与 Qt 两份 QM 在 bin、tests、process、process-guard 逐份匹配，英文对应目录没有译本。两个新中文树分别单建 Widget 和 Service，未生成另一个角色的 EXE。各自重建保持两个 QM 摘要，共用生成者为 `motedeck_qm`。仅在副本执行维护，从 17 条提取至 20 条，新增三条分别来自头文件、C++ 和 UI，补译后双配置各核对 20 条。 |
| AC-06、AC-07 · V3 | V3.1 下拉 3/3，V3.2 焦点与语音禁用 3/3，V3.3 主夹具与弹窗 2/2。每组合另跑全部 11 个 `Theme.*` 用例。32 格在 100 逻辑 DPI、DPR 1 留存取自实际渲染的颜色、采样区、字体、几何、交互计数和同实例状态。跟随模式分别使用白与黑活动色，固定模式各输入相反活动色。 |
| AC-08、AC-09 · V3 | 参数剔除子进程、三资源别名、首次 Qt 默认、保留原完整样式及重试恢复通过，样式通知沿用受控记录器。配置将 rcc 指成同前缀 moc 时明确拒绝并退出 1，正常树仅 UI 的 AUTORCC 引用同前缀 rcc。 |
| VX 与 009 查询回归 | 每组合通过 VX 3/3。共用入口隔离映像验证四个角色的空闲启动和退出、正常双准入、早停、失败回收和实际窗口销毁，以及已有查询用例。测试使用合成日志根和隔离进程。正式程序只核对构建、共用对象和二进制依赖。 |

三份 QSS 源共 11,977 字节，Release 内嵌资源数组合计 2,526 字节。四组合共核对 48 个正式、常规隔离及保护观察映像的共用入口对象、直接导入及运行文件。Widget 直接导入 Qt Core、Gui 和 Widgets，三个后台仅直接导入 Qt Core。各角色相对同工具链重建的 `cdeb765` Release 直接导入清单一致。正式程序各自生成非空 PDB。中文两份共享 QM 共 118,418 字节且与基线逐字节一致。MSVC 记录 `C4996` 和 Qt 启动库的 `LNK4099`，构建均退出 0。[二进制与体积](../../.build/c02-main-selfcheck/binaries.tsv) · [译本部署](../../.build/c02-main-selfcheck/deployment.tsv) · [32 格离屏记录](../../.build/c02-main-selfcheck/render-matrix.tsv) · [rcc 误配拒绝](../../.build/c02-main-selfcheck/rcc-reject.log)

| 语言 | Widget 基线字节 | Widget 本版字节 | Widget 增量 | Service / Receiver / Watchdog 本版字节 |
| --- | ---: | ---: | ---: | --- |
| zh_CN | 471,040 | 509,440 | +38,400 | 462,848 / 265,728 / 374,784 |
| en | 462,848 | 502,272 | +39,424 | 455,680 / 265,728 / 374,784 |

以上为主工作区实施者自查。F03 集中异常、I01 真实资源日志、I02 桌面与实机、I03 发布和干净机按原任务追踪。

### C03 主工作区独立代码审查

`ui_c03_audit` 对 `cdeb765` 基准及 23 项主工作区交审文件给出 `PASS`。实施和版本清单摘要前 12 位分别为 `7F5304E89F5C`、`0A9EA2C5A1B7`。逐项确认 17 项与隔离通过版一致，复核其余三项构建和入口接线。核对资源准入、查询入口、窗口、主题及译者销毁次序，以及 V3 主题和 32 格断言。本次独立验收采用同一批文件。

### C04 主工作区独立验收

2026-12-27，`ui_c04_verify` 在 `feature/client-architecture` 上独立验收 `cdeb765` 加上述 23 项文件，结论为 `PASS`。验前与验后逐项匹配 SHA-256。使用 CMake/CTest 3.24.2、VS 2022 x64 v143、MSVC 19.44.35214.0、SDK 10.0.26100.0、Qt 5.13.2 MSVC x64 和固定 GoogleTest 1.14.0 本地归档。英文显式选择，中文用缺省，两棵新树分别构建 Debug 和 Release。只运行离屏、隔离入口和合成数据。先前筛选 009 A 的命令未匹配测试，修正为实际套件名后四组各运行八项并通过，初次日志保留。[验前摘要](../../.build/c04-main-independent/before.sha256) · [验后摘要](../../.build/c04-main-independent/after.sha256) · [命令与结果](../../.build/c04-main-independent/verify.ps1) · [回归数据](../../.build/c04-main-independent/regressions.tsv)

| 验收范围 | 独立实证 |
| --- | --- |
| V0 · 四组合和全量 | 四组合构建及显式译文检查全部退出 0。各发现、执行并通过 147/147，core 23、buttons 1、resources 9、UI 14、process 18、diagnostics 22、config 50、discovery 10。无失败、跳过或超时。 |
| V1、V1-R · AC-01 至 AC-03 | 每组显式重新提取、校验 17 条及字节一致的对照 QM。原 TS 的 SHA-256 及 UTC 时间一致。中文四处部署的两份 QM 与原件相符，英文无中文运行译本。新树分别单建 Widget 和 Service，双配置验证各自是唯一生成的角色且重建保持两个 QM，生成者为 `motedeck_qm`。维护副本新增头文件、C++、UI 各一条，双配置精确校验并回读 20 条。全角占位符、错误 UI 提取及活动长度变体按契约拒绝，停用变体保持原 17 条及 QM，恢复后检查通过。[部署](../../.build/c04-main-independent/deployment.tsv) · [单目标](../../.build/c04-main-independent/supplement) · [V1-R](../../.build/c04-main-independent/supplement/V1-R/checked.txt) |
| V2、V2-R · AC-04、AC-05、AC-09 | 每组 V2 9/9，K/P 5/5。验证中文建窗前取词、真实取消按钮、Service 菜单取词、安装和逆序清理、英文零读、路径阈值与消歧。实测子进程路径 244 个 UTF-16 单元，标准及应用 QM 路径分别为 263 和 269 个单元。UNC 覆盖纯路径拼接。维护副本的生产键表及实际加载器在双配置通过完整、缺注释译本和恢复，变更消歧译文重链，改普通译文只更新 QM，截断 XML 在键表生成阶段退出 1，恢复通过。[长路径](../../.build/c04-main-independent/long-paths.tsv) · [生产键表实验](../../.build/c04-main-independent/supplement/maintenance-retry/checked.txt) |
| V3.1–V3.3 · AC-06、AC-07 | 每组下拉 3/3、按钮及焦点 3/3、主夹具与独立弹窗 2/2，另跑 `Theme.*` 11/11。32 格逐格留存 100 逻辑 DPI、DPR 1 下的实际颜色和采样区、布局、字体、交互计数与保留状态。跟随模式在白、黑活动色下分别渲染和操作，固定浅深分别输入相反活动色。下拉滚动、浏览与取消、单次提交、按钮键盘外环、选中和禁用状态均通过，语音样例动作计数为 0。[32 格实测](../../.build/c04-main-independent/render-matrix.tsv) |
| V3 · AC-08、AC-09 | 应用前剔除外部样式参数，三个内嵌别名与固定前缀 rcc 通过。首次失败保留 Qt 默认，已有主题失败保留完整旧样式，恢复重试通过。受控资源观察者区分资源和失败原因。把 rcc 错配为同前缀 moc 时，配置明确拒绝并退出 1。[写入点与顺序](../../.build/c04-main-independent/style-audit.txt) · [误配日志](../../.build/c04-main-independent/supplement/rcc/reject.log) |
| 009 A、VX 与查询 · AC-11 | 四组合各通过 A 8/8、VX 3/3、查询 7/7 和 005 B3 5/5。两种到达顺序均在双条件后才准入，早停与正常从受理到真实回收、迟到通知与安装撤销、真实窗口销毁及资源清理均通过。可恢复读取失败正常退出 0，交付失败保持零准入，清理失败实际退出 1。既有查询覆盖确认缺席、GUI 可响应、真实三条通道、业务接收态和关联隐私。[逐项条件](../../.build/c04-main-independent/process-coverage.md) · [运行结果](../../.build/c04-main-independent/process-results.tsv) |
| AC-10 · 依赖与体积 | 48 个正式、常规隔离、观察映像核对共用入口对象、直接导入、CRT 与 `asInvoker` 清单。Widget 导入 Qt Core、Gui、Widgets，其余仅直接导入 Qt Core。三表共 11,977 源字节，rcc 的 Release 内嵌资源数组共 2,526 字节。同工具链重建 `cdeb765` 后，中文 Widget 471,040 → 509,440 字节（+38,400），英文 462,848 → 502,272 字节（+39,424）。三后台逐角色为 0 增量、Release 直接导入相同。两份共享中文 QM 118,418 字节，与基线字节一致。四个正式 Release PDB 各自非空。构建记录有 C4996 及 Qt 启动库 LNK4099，四组合仍全部通过。[二进制与体积](../../.build/c04-main-independent/binaries.tsv) · [权限清单](../../.build/c04-main-independent/manifest-matrix.txt) |

本次覆盖 [002 T04a](../002-client-architecture/tasks.md#t04--界面生命周期与草稿) 的翻译工具、语言加载、共享 QSS、三种主题、离屏禁用与 TS 保护。F03 集中异常、I01 真实资源日志、I02 原版同状态桌面对照、产品页面与实际麦克风热点、托盘及实机、I03 完整发布和干净机仍按各自任务验收。T02c 的后续通信、接收停收和真实业务日志仍由 009 所属范围验收。
