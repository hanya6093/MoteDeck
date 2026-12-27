# 007 · 旧配置兼容实施方案

依据[需求](spec.md)、[验收清单](tasks.md)及 [002 配置约定第 6 节](../002-client-architecture/plan.md)。以下为拟定的库契约，路径相对 `apps/windows/motedeck-cpp/`。各节描述同一项 T03a 的内部职责，真实文件操作和 Service 事务另由 T03b 设计、审查和验证。

## 1. 模块与调用方式 · AC-01、AC-07 至 AC-09

在 `src/config/` 中使用 `motedeck::config` 命名空间。公开头只含标准库值类型。文本为自持有的 UTF-8，文件内容为带长度的字节串。实体键、应用 UUID、按键 ID、手势与文件种类用不同类型。外部输入不持有文档内部指针。

| 接口与文件 | 输入、结果与边界 |
| --- | --- |
| `entity_key.h` | `entityKeyFromContainer(uuidText)` 从合格容器求键，非法容器返回 `InvalidContainer`。`parseEntityKey(text)` 校验并持有已存键，非法键返回 `InvalidSelection`。两者在分配失败时返回 `Capacity`，见第 8 节。T05a 用前者关联容器，使用后者读取已存记录。两者都不枚举设备。 |
| `documents.h` | `DocumentSet` 按 `Settings, Bindings, Profiles` 顺序持有三个 `FileImage`。依次只对应 `config.json`、`key_bindings.json`、`app_profiles.chromecast-remote.json`。状态为 `Missing`、`Present(bytes)`、`ReadError` 或 `TooLarge`。后两者不携带数据。不接受路径或任意第四份文件。 |
| `snapshot.h` | `decode(DocumentSet, profileId)` 交付 `Snapshot` 或 `LoadFailure`。前者独占或共享只读的原始字节、解析树及规范化视图。视图含固定档案、已登记的可用键列表、可空的当前实体、桌面字段、当前实体的映射和有序型号库。失败仅有 `Preview` 和错误列表。预览与候选都不能当成有效基准。 |
| `mapping_view.h` | `MappingView` 按普通键与手势返回下文的状态、来源、可选普通动作、`legacyOnly` 标志及独立备注。`ProfileView` 含规范 UUID、名称、作用域、进程、切换热键和该行的映射。保留原始归属、语音数据和非目标档案仅供库内往返。对外没有“导出全部原文”或通用 JSON 改写接口。 |
| `changes.h` | `prepare(const Snapshot&, const ChangeSet&)` 返回 `NoChange`、`Prepared` 或 `Issue`。`Prepared` 仅含变更槽的新字节及重新解码后的预期视图。`ChangeSet` 必填档案、原实体（含显式未选择），再二选一提供单个选择操作或有序的普通字段操作。定义见第 6 节。 |

1. T03b 在 Service 的配置工作线程取得三份输入，区分缺失和访问失败。T03a 同步计算，不启动线程、回调或异步任务，不维护全局活动实体。调用者按值或只读共享持有结果，最后一个持有者退出时释放全部文档。UI、Receiver 和 Watchdog 均不获取完整文档。
2. 先对照 [004](../004-build-skeleton/plan.md) 的 `motedeck::kRemoteProfileId` 精确比较档案。空串、别名、设备名和其他型号拒绝。解码时先验证各槽，再用设置中的唯一选择投影两份逐设备数据，最后附上型号库。候选总是从本次传入的已验证快照复制，只改明确字段。批量操作全部验证后才交付结果。
3. T03b 将公开视图按用途裁剪给 Settings，在外层附 `configRevision`、检查请求身份与基准、复读磁盘、校验候选和完成事务。发现外部变化即中止并重新加载，不能给旧批次换一个基准再自动重试。T03a 只比较传入快照上的归属，不能检测快照外的变化或同一实体先离开又返回。T04 的草稿不进入原文档。T08a 接收 Service 转换的只读普通映射，不反向链接此库。

## 2. 原文档与输入保护 · AC-01、AC-04 至 AC-09

**格式。** `Missing` 在内存中分别对应无选择的桌面默认值、无用户绑定、空应用库（`profiles=[]`、`applied="automatic"`）。已有空对象仅在前两槽合法。`Present` 接受前导一个 UTF-8 BOM 或无 BOM，根必须是一个对象，之后仅允许 JSON 空白。拒绝空字节串、非法 UTF-8、未配对代理项、未转义控制字符、尾随逗号或第二个值、非法数字和同一对象内解码后重名的成员。读失败永不补默认文件。

**保真。** 在 `document_codec` 私有实现中按 JSON 语法扫描 UTF-8，用对象成员索引和数组顺序记录节点类型及原始字节范围。比较键名前先解转义，区分大小写。布尔、整数、带小数或指数的数、空值分别保存。模式要求整数时仅接受十进制整数词法并做范围检查，`true`、`1.0`、`"1"` 都不能充当版本号。不要用 Qt 5 的浮点数重建整份文档或先折叠重复键。未编辑子树直接复制原文，变更的容器按原顺序输出，新增成员按本方案字段顺序、同类新增键按字典序追加。新字符串使用标准转义，输出 UTF-8，保留已有 BOM，新文件无 BOM。容器空白可变，未改数字即使超过双精度精确整数范围也不变。

**限制。** 沿用[应用库限制](../../apps/windows/motedeck/src/motedeck/mapping_presets.py)，原始和候选应用库各最多 2 MiB，含 BOM 和换行。旧版[通用读取](../../apps/windows/motedeck/src/motedeck/config.py)未给前两槽设置同样上限，[saved_active_key](../../apps/windows/motedeck/src/motedeck/remote_selection.py) 的 1 MiB 只约束特定辅助读取。本版给前两槽各设 64 MiB，三槽嵌套容器深度上限均为 128（根为 1），限制解析内存和栈深。先查长度，再逐层检查偏移、计数与加法溢出。超限或分配失败返回当前阶段的 `Capacity`。这些新增边界之外的历史文件保留原件供重新评估。

**T03b 交接。** Service 最多读取上限加一个字节。确认不存在才给 `Missing`，打开失败或读到一半出错给 `ReadError`，读到第一个越限字节立即停止并给 `TooLarge`。在上限内确认读到文件尾才给 `Present`。不得截取前缀作为有效文档。T03a 对直接传入的过长 `Present` 也按 `TooLarge` 拒绝。保留原件指不改磁盘和调用者已有输入，T03a 无需获取未读取部分。

**版本。** 设置和绑定分别接受省略 `schema_version` 及整数 1–18，内存使用 v0.4.9 的 18 版含义。新建或发生明确变化的前两槽写 18。旧版运行时键 `_remote_settings_owner`、`_legacy_voice_trigger_mode`、`_removed_voice_bindings`、`_removed_windows_dictation`、`_configuration_read_only` 不属于磁盘格式，根出现则拒绝用于提交。绑定根不允许 `remote_selection` 或 `selected_device_profile`。其他未识别但未禁存的普通根扩展保留，不参与执行或向外投影。选择、逐设备记录及应用库按下文的封闭字段集检查，无法识别时保留原件并拒绝候选。

### 旧版字符处理

以[旧版 Windows CI](../../.github/workflows/windows-motedeck-ci.yml) 的 CPython 3.12.10 和 [UCD 15.0.0](https://docs.python.org/3.12/library/unicodedata.html) 为基准。沿用私有 UTF-8 扫描器逐个读取 Unicode 标量，解码转义及代理对后对直接字符和转义字符使用同一逻辑。只在文档偏移 0 处理一个 BOM。成员名、值、词元和每个子串即使以 U+FEFF 开头也须保留该标量并计长，不能在这些位置用会跳过签名的解码方式。不得依赖系统区域设置或追加 NFC、NFKC 等归一化。

| 旧版操作 | 适用位置与实现边界 |
| --- | --- |
| `str.casefold()` | 第 5 节档案名称、应用进程和非空切换热键查重，`validate_voice` 的来源比较，Quicker 前缀及第 6 节递归禁存键检查。查 UCD 默认完整折叠表，逐个标量按顺序输出映射中的所有标量，未列项保留自身。只对字段约定去空白的位置先去空白。禁存键不去空白。普通 JSON 键判重仍按精确标量序列。 |
| `str.lower()` | 旧后端、关闭和聚焦模式、`voice_hold` 及其槽前缀、持久化按键词元。只有 ASCII 固定词表需要命中，故只需 A–Z 转小写及 U+212A 转 `k`，其余非 ASCII 不能当作 ASCII 词元。数字后缀另查下行。U+0130 的旧小写含组合点，不能当作单独 `i`。U+017F 不得通过完整折叠当作 `s`。不改变原本精确匹配的档案、枚举或新模式。 |
| `\d`、十进制值 | 第 4 节语音槽后缀、旧聚焦点数字字符串及第 5 节语音编号和增益数字字符串仅把 UCD 类别 `Nd` 按十进制值转换。各自符号、下划线和范围规则不变。包括补充平面的数字。上标、罗马数字等不能参与转换。JSON 自身数字、版本词法、实体键和动态 VK 等保留原来的 ASCII 约束。 |
| `str.strip()` | 仅裁掉两端符合旧版空白定义的标量。使用 UCD 的 `Zs` 类别或双向类别 `WS`、`B`、`S`，共 29 项。U+FEFF 不在其中。字段长度按折叠前、相应清理步骤指定的标量数检查。 |

字符表只读、进程内静态持有，不加载文件，不改公开接口。表的准备、版本和许可见第 7 节。字符处理产生的临时文本只用于相应比较或解释。生成候选仍以原树为准。

### 旧值回退和精确存储

第 4 节按旧布尔语义读取的两个桌面开关和两类模式回退，遇到带小数或指数的 JSON 数字，按 CPython 的 binary64 最近舍入判断是否为零。正零、负零及下溢舍入至零均为假，非零次正规数为真。用与区域无关的转换，范围错误须区分下溢与上溢，不能一律当零。整数按原值是否为零判断，字符串 `"0"` 和 `"1e-400"` 仍是非空字符串。该判断不用于严格布尔、版本、精确数值比较及输出。不得为判真将原树数字转存为浮点数。

## 3. 实体与归属 · AC-02、AC-03、AC-07

对照 [remote_selection.container_key](../../apps/windows/motedeck/src/motedeck/remote_selection.py)。输入为标准分组 UUID 或 32 位十六进制形式，大小写均可，允许一对外花括号。先还原 16 字节，按 UUID 文本从左到右的网络字节序读取。拒绝缺位、错分隔符、非十六进制及 128 位整数 0、1。只对 ASCII `RemoteMic physical remote v1`、一个零字节及 16 字节依次拼接的结果使用 Qt Core 的 `QCryptographicHash::Sha256`，输出 64 个小写十六进制字符。不能对 Windows GUID 的原始结构内存或文本求值。已存键只接受完整的 `[0-9a-f]{64}`，不截断、不转换大写。合成向量见[清单 B2](tasks.md)。

选择缺失或为 `null` 等价于未选择。其余必须恰有整数 `schema=1`、`devices` 数组（最多 128 行）、`active` 字符串。每行恰有合法且全表唯一的 `key` 和非空字符串 `profile`。`active` 必须为空串或能在完整表中找到。先查重和校验引用，再区分两种用途。

- **保存的归属**取原始活动键，包含其他型号。旧模拟键是 ASCII `RemoteMic chromecast simulation v1` 的 SHA-256 小写十六进制值。此类旧行保留，不注册为新设备。旧扁平数据若已指向此类行，迁移时仍隔离在原键下。
- **可用的选择**只包含档案精确匹配且不属旧模拟键的行，保留原相对顺序。原活动键不在其中则对外为未选择，不转到列表首项。`selected_device_profile`、旧型号提示、蓝牙名与系统路径不参与推断。T05a 负责把 `Chromecast Remote` 与 `Google TV Remote` 候选核对到容器。

两份文件分别按 [remote_settings](../../apps/windows/motedeck/src/motedeck/remote_settings.py) 处理。下表只列逐设备字段。

| 槽 | 允许在 `records[key]` 和 `unassigned` 出现的字段 |
| --- | --- |
| Settings | `gain_db`、`voice_hotkey`、`voice_hotkeys`、`output_endpoint_name`、`output_endpoint_host_api`、`remote_recording_limit_seconds`。旧字段 `voice_shortcut_enabled`、`voice_trigger_mode`、`voice_program`、`voice_hotkeys_by_provider`、`remote_recording_mode` 只保留。 |
| Bindings | `bindings`、`secondary_bindings`、`combo_bindings`、`display_notes`、`physical_bindings`。每个出现的容器须为对象。 |

1. `remote_settings` 存在时恰有整数 `schema=1`、对象 `records`（最多 128 个合法键，允许不在设备表）和对象 `unassigned`。各行是上表字段的子集。已有记录为准，同时出现顶层逐设备字段则拒绝候选。对扁平值、未分配区及各行统一检查 `remote_recording_limit_seconds`，存在时须为 [60、120、180、300、600](../../apps/windows/motedeck/src/motedeck/voice_preferences.py) 之一的整数。其他语音值连同旧字段保留原文，不做语音迁移。
2. 缺少逐设备结构时，只采集该槽实际存在的上表字段。原活动键非空则只属于该键，无活动键则只属于 `unassigned`。两槽独立判断。未选择时不对外暴露未分配值。已选择但对应记录缺失时使用该档案新设备视图，不继承未分配区或另一行。
3. **活动键改变**时，对尚未迁移且已有数据的槽建立逐设备结构，移动实际字段到原主或未分配区并移除顶层副本。保留已有其他行，不用默认值覆盖旧行。为新活动实体在两个记录表各确保一行，若无则建空对象，允许首次选择时为此创建绑定文件。取消活动选择不创建缺失的绑定文件。设置根写入唯一选择，移除已失效的派生字段 `selected_device_profile`。不在其他文档写选择或运行标记。若候选需第 129 行则整批失败，不驱逐旧行。
4. **活动键未变**时，普通编辑沿用各槽当前的扁平或逐设备格式，不为无关设置执行迁移。若编辑时绑定槽缺失且已选实体，建立只含该实体记录的逐设备结构。桌面单项编辑不改变已存选择或其他型号。无实际字段变化不触发升级。
5. **移除**比较原始 `active` 与目标键。相同则删登记行、清空指针并按第 3 条处理。不同则只删 `devices` 中的目标行并按第 2 节处理设置版本，保留其余行的顺序、原 `active`、`selected_device_profile` 的存在性和值、顶层旧数据与所有记录。此时仅有设置候选，不迁移两槽、不清空其他型号指针、不创建绑定文件。两种移除均保留两份记录，重加时优先取原记录。

## 4. 桌面、映射与语音占位 · AC-04、AC-06、AC-07

**桌面字段。** 对照 [config.default_config 与 _normalize_desktop_behavior](../../apps/windows/motedeck/src/motedeck/config.py)。`launch_bridge_on_app_start`、`diagnostic_trace_enabled` 缺省为假，读取按旧布尔转换（空值、零、假和空串或空容器为假），新值只接受布尔。`close_behavior` 去首尾空白后只识别 `quit` 和 `hide_to_tray`，其他值视为后者。`brand_icon_mode` 取整数 0 或 1，异常时显示 0。`openmexia_auto_connect` 只有布尔真为开，供后续非语音设备联动判断。上述字段保留值来源，读取回退不自动修正原件。其余字段例如 `retry_delay`、`max_retry_delay`、`hid_helper_setup_prompted_offer_id` 与插件、输入源、语音按键表及其镜像均留在原处。

**默认表。** 使用 004 的 `buttons::ordinaryButtonIds()`，对照 [remote_layout.default_actions](../../apps/windows/motedeck/src/motedeck/remote_layout.py) 与 [key_mapping.default_button_actions](../../apps/windows/motedeck/src/motedeck/key_mapping.py)。下表只补齐有效实体缺失的全局单击，未选择时仅作为独立的档案模板。已保存的 `disabled` 或语音动作优先。次级手势、备注、物理和组合项不补动作。旧数据中单独保留的 `mic` 默认含义为 `voice_hold`，本步不创建缺失的语音绑定。

| 普通键 | 全局单击默认 `kind`（依次对应） |
| --- | --- |
| `up, left, ok, right, down` | `arrow_up, arrow_left, return, arrow_right, arrow_down` |
| `back, home, volume_mute` | `delete_backward, show_desktop, system_volume_mute` |
| `youtube, netflix, power, input_source` | `disabled, disabled, escape, disabled` |
| `volume_up, volume_down` | `system_volume_up, system_volume_down` |

**存储状态。** 单击在 `bindings[button]`，双击和长按在 `secondary_bindings[button][double_click 或 long_press]`，备注在 `display_notes[button][trigger]`，单击备注用 `single_click`。动作和备注各自报告来源 `Stored`、`Default` 或 `Absent`。动作状态为 `Missing`、`Disabled`、`Ordinary`、`VoiceReserved` 或 `Invalid`，备注为 `Missing`、`Text` 或 `Invalid`。仅应用行的缺项可查同一实体对应的全局格，动作与备注分别查。T03a 保留两层，T08a 负责选择前台并路由。

**逐设备损坏隔离。** 先做全树隐私和第 3 节结构校验，后按下表处理扁平及逐设备绑定。原版[动作查询](../../apps/windows/motedeck/src/motedeck/key_mapping.py)会隔离损坏动作。新模块同时保留未编辑的原文。应用库另按第 5 节严格校验。

| 输入 | 投影和变更规则 |
| --- | --- |
| 第 3 节五个绑定容器中任一个存在却非对象 | 整槽 `Validate/InvalidDocument`，无可提交基准。 |
| `secondary_bindings.ok` 非对象，如 `null` | 该键的两个次级动作均为实存 `Invalid`，禁止向该节点内写入或清除动作。单击及独立的正常备注不受影响。其他普通键同理。 |
| `display_notes.ok` 非对象，或其中某个手势值非字符串 | 前者锁定本键三条备注并标为 `Invalid`，后者只锁定和标记该备注，不影响动作。 |
| 单个主、次动作值非对象、未知种类或参数无效 | 先判下文语音保护，再把其余损坏格标为实存 `Invalid`，不回落，不生成可执行数据，锁定该动作。独立的正常备注仍可编辑。 |
| 非目标键、未知触发器、物理签名、组合层 | 原样保留，不投影为普通动作，不接受对应编辑。清除已知触发器后仍有未知子项则保留父对象。不因旧备注表缺少 YT、NF 和信源而清除其数据。 |

写入或清除已锁定的位置返回 `Merge/ProtectedField`，包括以清除缺项为由替换坏父节点。上述局部 `Invalid` 不影响其他合法格的往返。未识别的目标键或触发器返回 `Merge/InvalidChange`。只有真正缺失的节点可按需补建。

### 旧动作读取与新输入

`Ordinary` 提供值对象 `ActionData`，含原始 `kind`、按序 `keys`、可选 `inject_mode`、对应种类的专有字段和有序子步骤，不含可执行对象。区分原文、校验时的解释和对外的值。读旧数据先按 [ButtonAction.from_dict](../../apps/windows/motedeck/src/motedeck/key_mapping.py) 解释，应用库再按 [_validate_action](../../apps/windows/motedeck/src/motedeck/mapping_presets.py) 校验解释后的顶层动作。应用库顶层和新动作的字段限 `ACTION_FIELDS`，旧子步骤、旧实体动作中 `from_dict` 忽略的扩展只留在原树，全树隐私检查始终有效。T08a 负责运行时的快捷键等价解释，T04e 负责编辑器与后端适用性检查。

- `kind` 限原版 `ActionKind` 字符串，`keys` 缺省空列表，只有 `key_combo` 需要非空字符串列表，每个字符串去首尾空白后非空，另按下表区分上下文。鼠标按住只用于长按。新 `inject_mode` 限 `sendinput`、`winuhid`、`interception`。读取时省略按 `sendinput` 理解，已存其他取值保留并按旧版回退。编辑时见第 6 节。
- `quicker_uri` 校验 `uri` 的 `quicker:runaction:` 前缀、非空动作标识及 2048 字符上限。`openmexia_device` 的 `device, op, label` 各为非空单行文本且不超过 256 个字符。`open_application` 或 `close_application` 的 `specified` 方式需要 `target`，去空白和外引号后为非空单行文本、最多 260 字符。关闭方式 `current` 不带目标。`open_remote_mic` 是[打开设置](../../apps/windows/motedeck/src/motedeck/action_executor.py)的旧动作。
- `focus_input` 的 `focus_mode` 为 `auto, element, shortcut, point`，除自动外分别要求非空 `focus_signature`、非空 `focus_keys` 字符串列表或两项 `focus_point`。其余模式不得携带这些专有字段。`composite` 要求 1–20 项 `steps`，逐项先解释再检查旧 `COMPOSITE_STEP_KINDS`，禁止再次嵌套。配置解析不启动程序、不注册热键、不访问联动服务。

**存量字段的解释。** 下表同时适用于两种存储和旧复合步骤。已有字段的类型、是否存在、原值和顺序仍以原树为准，投影不能作为整格回写模板。按 Unicode 码点计算长度，去两端空白同旧 `strip()`，单行校验在所述清理后拒绝 NUL、CR、LF。

| 字段 | 读入和普通视图 | 拒绝例 |
| --- | --- | --- |
| `uri` | 缺失视为空，存在须为字符串。去两端空白后，非 Quicker 只允许空，视图省略。Quicker 校验前缀时不分大小写，前缀后至首个 `?` 的标识去空白不得为空。视图用标准小写前缀和原后缀。 | 非 Quicker 带非空 URI 或 `null`，Quicker 仅有参数。 |
| `close_mode`、`focus_mode` | 对应动作缺项或旧假值（`null`、`false`、数值零、空字符串、空数组或空对象）分别按 `specified`、`auto` 校验并在视图给出有效模式。其余值须为去空白转小写后命中的模式。`open_application` 中旧版忽略的 `close_mode` 不投影。两类应用目标按去空白、去两端双引号、再去空白取值，OpenMexia 三字段取去空白后的值。 | 仅含空白的非空模式、指定方式缺目标、当前方式带目标、其他无关动作带模式。 |
| `focus_point` | 恰有两项。按旧 `float` 读取数字、布尔（0 或 1）或数值字符串。字符串允许首尾空白、正负号、十进制小数及指数，数字可为 Unicode 十进制数字，数字间允许单个下划线。结果钳至 0–1，含正负无穷分别到 1、0。视图两个分量均为 JSON 十进制数字词法，区间内的原数字保留精度，其他值给出等值可回读数字。 | `null`、非数文本、长度错误、不能转换或无法给出合法坐标的值。如字符串 `"NaN"` 在旧 [focus_action_text](../../apps/windows/motedeck/src/motedeck/settings_ui.py) 中无法取整，不产生可用映射。 |
| 签名、按键、注入模式 | 旧签名去首尾空白后须非空，视图最多前 2048 字符。`keys`、`focus_keys` 的校验使用去空白转小写值，视图保留原有词元和顺序。旧后端合法值规范为小写，缺失或未知值不投影为自定义后端。 | 旧签名非文本、键列表内空白词元、聚焦模式与专有字段不符。 |
| `mouse_wheel_up`、`mouse_wheel_down` | 先按非组合键动作验证原参数，再按 `key_combo` 的 `pageup`、`pagedown` 审核顶层和步骤资格。原树、普通视图的 `kind` 及步骤顺序保留滚轮编码，T08a 执行上述等价解释。 | 原滚轮附非空 `keys`，非白名单步骤，递归复合。 |

**新输入边界。** 新写入仅接受适用于该种类的专有字段，非 Quicker 省略 `uri`，启动程序省略 `close_mode`。关闭和聚焦允许缺省模式，显式模式须是有效枚举。新签名最多 2048 字符。新坐标由 `ActionData.focusPoint` 传递两个 0–1 的 JSON 数字词法，编码为数字，不允许带引号的字符串、非数、前导加号或靠钳位通过校验。旧滚轮只作读取，新编辑使用对应按键组合。旧值不合格时按所属层判断为实体单格 `Invalid` 或应用整库 `Validate/InvalidDocument`，语音保护优先级见下文。非法新增普通值为 `Merge/InvalidChange`，不借旧值转换放宽新输入。

### 快捷键的四种校验上下文

对照 [mapping_presets 的 validate_hotkey 与 _validate_action](../../apps/windows/motedeck/src/motedeck/mapping_presets.py)、[settings_ui 的 normalize_mapping_hotkey_text](../../apps/windows/motedeck/src/motedeck/settings_ui.py) 和 [HotkeySpec.from_user_text](../../apps/windows/motedeck/src/motedeck/hotkey.py)。这里的按键为持久化词元，UI 中英文显示名转换归 T04e。检查时临时规范化，不重排或改写已有 `keys`。

| 上下文 | 校验与失败 |
| --- | --- |
| 实体文件实存的顶层 `key_combo` | 依旧版 `ButtonAction.from_dict` 宽容读入有序非空字符串列表。与新规则不符的旧组合保留原列表，标出 `legacyOnly` 供界面区分，不据此授权执行。结构错误按局部 `Invalid` 隔离。 |
| 应用库所有行的单击、双击和长按顶层 `key_combo` | 必须逐键且整组通过以下规则，失败为 `Validate/InvalidDocument`。新写入实体或应用的顶层组合也须通过，失败为 `Merge/InvalidChange`。 |
| 已存 `composite.steps` 中的组合、`focus_keys` | 按旧 `from_dict` 和对应容器、子种类验证，不对这些旧子项增加顶层快捷键整组限制。新输入的组合子步骤和聚焦快捷键执行下述逐键及整组校验。非目标手势编辑不重建复合动作。 |
| 应用档案切换 `hotkey` | 第 5 节长度限制。去首尾空白后若非空，按 `+` 切分、忽略空串，须有 1–6 个词元，仅逐键检查。不对切换热键套用按键映射的整组限制，如 `a+b` 在此可读。 |

1. 按[旧版按键词表](../../apps/windows/motedeck/src/motedeck/win32_keys.py)的 `resolve_vk_codes` 去两端空白、转小写。接受 `VK_CODES`（含别名、字母、数字、F1–F24 与数字小键盘表）或恰为 `vk_` 加两位十六进制的动态键。拒绝 `UNSUPPORTED_KEY_MESSAGES` 中的词元和动态值 `00, ff, 01, 02, 04, 05, 06, e5, e7`。不接受 UI 显示名或未知键。
2. 整组检查时按 `canonical_key_token` 折叠别名。修饰键按 `ctrl, shift, alt, win, lctrl, rctrl, lshift, rshift, lalt, ralt, lwin, rwin` 识别。先把动态键看作非修饰键，若唯一这样的非修饰词元是动态修饰键，则保留它作原触发键。其他动态键按 `key_token_for_vk` 还原命名词元（`5b` 对应 `lwin`），无名称的保留动态词元。
3. 在去重前拒绝超过一个非修饰键，包括两次相同普通键。对重复修饰词元保留最后一次出现。若只有修饰键，则最后一个作为触发键。单独 `win` 按映射规则解释为 `lwin`，单独 `ctrl`、`shift`、`alt` 拒绝，单独左右修饰键及 `lctrl+win` 可用。其他组合的唯一普通键为触发键。若触发键解析为 Delete，且同时含 Ctrl 类和 Alt 类修饰键（含左右及动态别名），拒绝整组。

### 语音占位和编辑归属

- `mic` 的所有手势与备注均锁定，即使是普通动作。逐设备普通键上只要 `kind` 可识别为 `voice`、`voice_toggle`、`voice_hold`、数字槽 2–99 或 `voice_mode_cycle`，先标为 `VoiceReserved`，再检查其他参数。按旧 `voice_slot_from_kind` 去两端空白并转小写，裸 `voice_hold` 为槽 1。数字后缀按 `ActionKind._missing_` 的 `voice_hold_(\d+)` 识别，一个或多个 Unicode 十进制数字，可含前导零，按数值限 2–99。`voice_hold_２` 与 `voice_hold_02` 均锁定，`voice_hold_1`、`voice_hold_100`、带符号或非十进制后缀不构成槽。其他枚举按原字符串精确匹配。参数损坏不降为普通格，不泄露参数，不解释为按住。
- 应用库先按旧版严格验证。主映射可存有效语音槽。已淘汰的 `voice`、`voice_toggle`、次级语音槽或损坏参数均拒绝整库。`voice_mode_cycle` 在旧版是独立的模式切换动作，单击、双击、长按均可读。本阶段把通过校验的语音槽及模式切换均作为 `VoiceReserved`。
- 实存占位锁定本层该手势的动作与备注，禁止改写或清除，且不向下查询。其他手势独立。禁止在任何层新建语音动作或在复合步骤中夹带语音。当前手势是否允许写入以目标层的实存数据判断。
- 应用缺项且当前实体全局为 `VoiceReserved` 时，应用格自身仍为 `Absent/Missing`，合并查看显示继承的语音占位，无可执行动作。允许对这个空的应用格设置独立的普通动作、显式禁用或备注，只改应用库。仅备注不会解除继承的语音占位。清除本应用的普通动作后再次继承，独立备注不随之删除。换到 B 后只按 B 的全局值和同一共享覆盖解释。禁止为创建或清除覆盖改写任何实体行。

## 5. 共享的应用档案 · AC-05、AC-06、AC-08

按 [AppProfileStore._validate_document](../../apps/windows/motedeck/src/motedeck/app_profiles.py) 检查恰有 `schema_version, profiles, applied`。版本为整数 4、5 或 6，最多 100 行。`applied` 只能是 `automatic` 或已存在的规范 UUID。当前全局设置不作为 `automatic` 实体行写入。加载旧版本只补视图。首次实际改动该库才生成版本 6，给所有缺失的旧版字段添加下表默认值，现有语音字段保持原文。

| 版本 | 各行字段及验证 |
| --- | --- |
| 4 | 恰有 `id, name, scope, process, hotkey, mapping`。UUID 按规范文本比较。名称先检查原字符串无 U+0000–001F，再去两端空白取 1–64 字符。作用域限 `global` 和 `app`，后者进程非空。进程、快捷键接受 `null` 作为空串，其余必须为字符串。先去两端空白，进程再检查最多 128 字符且无 U+0000–001F。快捷键最多 64 字符，非空时按第 4 节检查。视图使用上述去空白值。ID、名称、应用进程、非空快捷键分别查重，文本按 Unicode 大小写折叠比较。 |
| 5 | 在 4 上增加 `voice_input_source, voice_local_input_device`。4 版默认 `remote`、空串。按 `validate_voice` 要求两个字符串。来源去两端空白及大小写折叠后为 `remote` 或 `local`。设备名去两端空白后最多 128 字符且无 U+0000–001F。远程来源在旧版校验结果中设备名视为空，普通编辑不因此删除设备名。 |
| 6 | 在 5 上增加 `voice_keys`。4、5 版默认空数组。6 版须为最多 99 项的数组，逐行按下表检查。保留原顺序、关闭项及可选字段的缺失状态。编号 1–99 且唯一，不因排序重编号，不改写插件、徽章、增益等字段。 |

**语音槽仅作读入检查。** 对照 [validate_voice_keys](../../apps/windows/motedeck/src/motedeck/app_profiles.py) 和 [config 中的徽章、TSF 回退](../../apps/windows/motedeck/src/motedeck/config.py)。行必须是对象，必填 `id, name, hotkey, source, device, enabled, plugin`，可选字段仅限下表。未知字段、缺必填、转换失败、越界槽号或规范后重复均为 `Profiles/Validate/InvalidDocument`。列表超量为 `Profiles/Validate/Capacity`。不向普通视图或预览提供这些字段。可省略不影响接受与查重的运行时转换，禁止把任何归一化副本写入候选。

| 字段 | 接受条件与含义 |
| --- | --- |
| `id`、可选 `gain_steps` | 仿旧十进制 `int`。整数按值，布尔按 0/1，有限小数与指数形式按旧浮点值向零截断。字符串去两端空白后允许正负号和至少一个 Unicode 十进制数字，数字间允许单个下划线。拒绝 `null`、非数、容器、带小数点或指数的字符串。编号转换后限 1–99，按转换结果在该行所属的语音列表内查重。增益仅在缺项时默认 0，转换后按旧版限到 −3 至 3，超出此范围不拒读。判断范围和重复时不得截成固定宽度后回绕。 |
| `name, hotkey, plugin`、可选 `plugin_mode` | 原字符串各至多 64、128、64、64 字符，允许为空。语音热键不按按键映射或应用切换热键验证。`enabled` 必须是 JSON 布尔，`source, device` 使用 5 版同一检查。 |
| 可选 `short_press_resend, gain_auto, tsf_switch` | 缺项或布尔 `false` 表示关闭，其余已存值包括 `null` 与数字 0 均能读取。插件名去空白非空时旧版忽略 TSF 开关。 |
| 可选 `tsf_profile, badge_text, badge_glyph, badge_color, badge_bg` | 旧版规范化函数对不适用或非字符串值回退，保留原 JSON。除全树隐私、格式和容量限制外，不因这些可选值而拒绝整库。 |

以上转换仅适用于列明字段。`schema_version`、嵌套 `schema` 和录音时限仍按第 2、3 节的严格整数检查。语音槽表允许缺槽，校验映射时不强制为每个占位找到启用行，也不补齐、排序或删除未引用行。

每行 `mapping` 只含对象 `bindings, secondary_bindings, display_notes`，键集限 14 个普通键及 `mic`。全局副本要求全部 15 个主键，应用行允许任意子集甚至全空。次级映射只允许双击、长按，备注只允许三种手势和不超过 256 个字符的字符串。完整验证每行每个动作，不认识的应用动作拒绝整个库。逐设备的 `physical_bindings` 或 `combo_bindings` 不得进入应用库。T03a 仅支持修改已有行的普通手势或备注。新增、删除、改名、重排、切换标记及导入导出的编辑契约由 T04e 在接入前单独细化。

## 6. 变更与失败恢复 · AC-03 至 AC-08

每批先检查精确档案及 `expectedActive` 与可用选择一致。没有选择时只允许桌面或选择操作。T05a 负责证明新键来自有效候选，本库只核对格式、档案和现有归属。新键不能是模拟键或与其他型号登记冲突。重复修改同一目标、空目标或未知操作整体拒绝。桌面以字段名判重，映射以所属实体或应用行、键、手势、动作或备注四项判重，同一手势可以同时改动作与备注。空批次无变化。

| 操作 | 允许变化 |
| --- | --- |
| `Select(key, profile)`、`Remove(key)` | 单独一批。选择已登记目标或在末尾新增并选定。移除仅限已登记的目标档案行。按第 3 节生成候选，不修改共享库。重复选择当前实体无变化。 |
| `SetDesktop(field, value)` | 仅第 4 节的五个桌面字段，按列出的写入类型或枚举检查。显式添加缺失值与无编辑区分，重复相同实存值无变化。 |
| `SetAction`、`ClearAction` | 目标为当前实体或已有应用库 UUID，再指定普通键及手势。动作只接受第 4 节的普通动作或显式 `disabled`。清除删除这一格，实体单击恢复默认，次级恢复缺失，应用行恢复继承。全局副本不允许清除必填主键。第 4 节锁定项拒绝写入与清除。 |
| `SetNote`、`ClearNote` | 同一目标与保护规则。只替换或删除该手势的字符串，应用库遵守 256 字符限制。清除动作或备注时仅在本次确实删除了子项且该键对应子对象已空时删除该子对象，保留所属映射容器。清除缺项无变化。 |

**存储层的相等性。** 先检查归属、操作冲突、保护及新值合法性，再比较是否改变实存数据。两个同目标操作即使值相同也拒绝。空批次仍需通过档案和原实体校验。

1. 以目标层是否存在和字段的 JSON 值比较。对象成员顺序、字符串转义和空白排版不影响比较。类型、数值、字符串内容、数组顺序和字段存在性分别比较，数字按原始十进制值精确比较，整数与非整数词法区分。无语义动作折算，不因有效值相同合并两个存储状态。清除缺项或写入相同实存值返回 `NoChange`，保留原始字节及版本。对缺项显式设置默认值会新增字段。应用缺项与实存的 `disabled` 不等。
2. `SetAction` 传入动作字段并以独立的可选注入模式参数表示用户是否修改后端。未指定时，目标格原有的 `inject_mode` 连同未知值原样保留。原格没有该字段时仍省略，不从别的格或继承来源复制。新指定值必须是小写合法枚举。实存字符串按旧 `strip().lower()` 识别为合法模式且与指定值相同，保留整个原成员，包括空白、大小写和转义。此规则也适用于原来显式写出的 `sendinput` 和同批另改动作的情况。未知值的运行时回退不构成等值。确需更换时指定 `sendinput` 则移除旧字段，原本缺失则继续省略，其他指定模式按新值写入。比较前按以上规则合并模式。其余字段按动作值对象实际提供的可选字段及顺序比较。未改动作不因更新备注而重写。
3. 顶层 `ActionData.injectMode` 仅用于读取。T04e 构造顶层新动作时应省略这一成员，修改意图只通过 `SetAction.injectMode` 表达。若顶层新动作仍带该成员，按 `Merge/InvalidChange` 拒绝，避免静默丢弃请求或来自继承格的模式。子步骤的可选 `injectMode` 属于步骤本身，必须为合法值。

**T04e 的编辑转换。** 对照[旧控制器保存](../../apps/windows/motedeck/src/motedeck/qt_settings_controller.py)、[次级手势保存](../../apps/windows/motedeck/src/motedeck/settings_ui.py)和[应用覆盖比较](../../apps/windows/motedeck/src/motedeck/app_profiles.py)的 `overlay_snapshot`。本库只执行存储操作。T04e 根据明确编辑过的格生成操作，不能从整套显示值反向替换应用库。

- 空草稿、未编辑或恢复所有原值时不发操作。实体次级明确选“未设置”发 `ClearAction`。应用次级明确选“未设置”按 `disabled` 比较，若全局为普通动作或语音占位则发 `SetAction(disabled)`，不会恢复该全局动作。明确移除应用覆盖的意图对应 `ClearAction`。
- 对已编辑应用格按旧 `_comparable_mapping` 的动作归一化与当前实体全局同格比较，缺失次级按默认禁用参与比较。若普通编辑与全局等值，原有覆盖发 `ClearAction`，本无覆盖则不发。不同则发 `SetAction`。等值判断不把语音占位当禁用。未编辑的实存覆盖即使与当前全局等值也不丢弃。后端是否明确更换、备注是否清除分别表达，禁止套用到同键其余手势。

### 合并与原基准核对

1. 对未改快照校验整批。根据原树和请求，在修改前固定预期的槽集、目标位置、增删后的存在性与值、旧后端保留规则、原始和新选择、允许的迁移及版本变化。无实际变化才返回 `NoChange`。不能从合并产物反推出预期差异。
2. 复制受影响树并按请求顺序修改。只为实际新增值补必要父节点。按第 2、3、5 节执行本次确需的归属与版本变换。仅替换相应输入槽重新解码。保留编码前后对照，另用不修改树的内部核对函数对照**原快照、上述预期与实际读回**。函数只读，无需对外增加接口、运行时测试开关或第二套编码器。
3. 先核对候选槽集、顺序、BOM 和选择，再对每个实际目标核对值、缺项与父容器存废。其余节点递归核对类型、成员、原有相对顺序、数组顺序和未改数值词法。未动子树按第 2 节原文拷贝。按应用行 UUID 和实体键核对归属，不用当前活动视图替代全部记录。未涉及槽必须保持缺失或逐字节不变。只允许下表差异。

| 变化 | 允许差异及必须保留的内容 |
| --- | --- |
| 字段编辑 | 仅实变项及必要父节点，桌面只动指定字段，动作不能改同手势备注，反之亦然。保留相邻格、坏节点、未知扩展、组合、物理、语音和未指定更换的后端。原本缺失的绑定槽按第 3 节建立目标行。 |
| 选择或移除 | 第 3 节允许的登记行、活动指针和派生字段差异。逐槽核对所有旧扁平字段恰好迁移到原主或未分配区，已迁移的每行、未登记键和未分配区均保留。只允许为缺行的新活动实体补空行，移除非活动行不允许迁移。 |
| 版本变化 | 仅实变槽提升到指定版本。旧应用库只为原版本缺少的字段添加第 5 节指定的默认值。检查每行 UUID、位置和已有语音快照不变，不用规范化视图覆盖原树。 |

4. 任何多改、漏改、错改、移位或校验失败均废弃整批，按错误表返回。旧快照及全部字节不动。通过后按绑定、应用库、设置的顺序列出变更槽，`expectedView` 取本次确认后的完整视图。T03b 负责正式替换、逐份回读、事务标记、确认与回滚。生成候选不代表保存成功。

**成员顺序。** 判断请求有无实变仍用无序对象等值。已生成候选的顺序另按原树、请求和下列字段表预先确定。对每个对象逐项核对完整有序成员名和对应值，包括整体替换的动作、复合步骤对象、选择对象与新建记录。对保留成员维持原相对顺序及键名写法，删除只移除对应位置。扁平字段作为一组迁移时保留其原相对顺序。新增成员按下表取本次存在的子序列，排在保留成员之后，独立于请求、散列表和解析器的迭代顺序。不能先把候选重排再核对。

| 容器 | 新增成员的顺序 |
| --- | --- |
| 设置根、绑定根 | 设置按 `schema_version, remote_selection, remote_settings` 后接第 4 节桌面五字段列出顺序。绑定按 `schema_version, remote_settings` 后接第 3 节绑定字段顺序。 |
| 选择、登记行、逐设备外层、记录 | 分别按 `schema, devices, active` 和 `key, profile`、`schema, records, unassigned`、第 3 节该槽字段顺序。`devices` 数组沿用第 3 节的行顺序。 |
| `records` 内的实体键、映射或备注表内的按键 ID、按键内的手势 | 新实体键与按键 ID 各按 ASCII 字典序。手势按 `single_click, double_click, long_press`。 |
| 普通动作及其步骤 | `kind, keys, uri, inject_mode, device, op, label, target, close_mode, steps, focus_mode, focus_signature, focus_keys, focus_point`。数组顺序按请求，替换同位置步骤对象时仍保留共用成员的原相对顺序。 |
| 旧应用行升级 | `voice_input_source, voice_local_input_device, voice_keys`。已有项不重排。 |

**错误契约。** `Issue` 仅含文件种类（可空）、阶段及下列封闭原因码。公共档案校验先于各槽。各槽独立收集首个可判定错误，按槽顺序返回。同一槽先读、解码，后检查隐私、版本、容量与字段，再判跨行引用。处理批次时先校验档案和原实体，再查重复与目标、保护、新值、容量，最后核对结果。每个阶段内存不足均用该阶段的 `Capacity`。禁止带原文、字段路径、偏移附近字节、系统异常文本或实体键。

解码错误标明来源槽。批次档案、原实体和整批形式错误不带槽。单项错误用对应槽，选择与桌面为 `Settings`、实体映射为 `Bindings`、应用行为 `Profiles`。同目标冲突取该目标槽。候选超限或校验失败用实际违规槽，跨槽归属不符记 `Settings`。

| 条件 | 阶段及原因 |
| --- | --- |
| 容器转换失败、单独解析已存实体键失败、解码入参档案错误 | 依次 `Validate/InvalidContainer`、`Validate/InvalidSelection`、`Validate/ProfileMismatch`，均无文件槽。 |
| 输入 `ReadError`、`TooLarge` 或过长的 `Present` | 前者 `Read/ReadFailed`，后两者 `Read/Capacity`。 |
| 空文件、非法编码、语法错误、重复成员、深度越限 | 深度为 `Decode/Capacity`，其余为 `Decode/InvalidJson`。合法 JSON 但非对象根为 `Validate/InvalidDocument`。 |
| 任一层禁存字段、版本错误、超量 | 禁存为 `Validate/ForbiddenIdentity`。根 `schema_version` 和已有对象 `remote_selection.schema`、`remote_settings.schema` 均按版本判断。缺必填版本、布尔或其他非整数版本为 `Validate/InvalidDocument`，整数版本不在该格式允许集合为 `Validate/UnsupportedVersion`。设备、记录、应用行或语音键数量超限为 `Validate/Capacity`。 |
| 选择、逐设备或应用结构错误 | 选择对象或行字段不全、字段类型或键格式错误、重复设备键为 `Validate/InvalidSelection`。非空且合法的活动键找不到登记行是 `Project/InvalidSelection`。其他错误包括坏记录、录音时间非法、运行键、未知应用标记、重复进程、字段长度超限、坏应用动作或切换热键，均为 `Validate/InvalidDocument`。第 4 节局部损坏仅标记，不返回整槽错误。 |
| 变更请求不合法 | 入参或目标档案不符、选中与同键已存型号冲突为 `Merge/ProfileMismatch`。原实体不符为 `Merge/OwnerMismatch`。选择模拟键、坏键或移除未登记行是 `Merge/InvalidSelection`。操作冲突、未选择时改映射、未知行、非法普通字段、组合或快捷键为 `Merge/InvalidChange`。写入、删除锁定位置或新建顶层语音绑定为 `Merge/ProtectedField`。 |
| 候选长度、深度或行数越限、候选无法重解码或对照不符 | 越限一律 `Merge/Capacity`，其余 `Verify/VerificationFailed`。均无候选。 |

| 原因码 | 处置与后续 [005](../005-process-logging/plan.md) 原因 |
| --- | --- |
| `ReadFailed`、`Capacity` | 不使用默认数据代替，分别映射 `io`、`capacity`。 |
| `InvalidJson`、`InvalidDocument`、`UnsupportedVersion` | 编码和结构错误映射 `format`，未知版本映射 `unsupported`。 |
| `ForbiddenIdentity`、`InvalidContainer`、`InvalidSelection`、`ProfileMismatch` | 拒绝身份或档案，映射 `identity`。 |
| `OwnerMismatch`、`InvalidChange`、`ProtectedField`、`VerificationFailed` | 分别映射 `stale`、`invalid`、`unsupported`、`unconfirmed`，失败无候选。 |

按 [config.FORBIDDEN_KEYS](../../apps/windows/motedeck/src/motedeck/config.py) 检查三槽及候选全部层级，包括对象数组、未选设备及未知扩展。成员名解码后忽略大小写，拒绝 `address, bluetooth_address, bt_address, mac_address, device_match, device_id, ble_device_id, device_path, hid_device_path, raw_device_path, device_token, interface_id, device_interface_id`。OpenMexia 的 `device` 是动作参数，仍须保密。错误和测试失败只报告类别与计数，不记录任何输入、动作、备注、凭据、路径、音频、识别文本或其摘要。库内无日志输出。T03b 用 005 的 `config/load`、`config/verify` 等事件承接，T03a 不产生语音事件。

### 只读预览

解码失败返回独立的 `Preview`。档案不符则预览为空。读失败、无法解析、根或根版本无效、含运行键或触犯禁存规则的槽不投影。其余按以下顺序提取，禁用条件优先。

- 设置根可信时可取桌面视图。只有选择表及其引用独立通过校验才给出可用设备与选择。选择损坏或不能确认目标实体时不返回任何逐设备值。
- 绑定只预览能确认归属的实际行。扁平数据须通过容器检查。逐设备数据要求外层字段、版本、记录表容量与键、未分配区对象类型、无顶层冲突、目标行存在且独立有效。仅其他行内容损坏时，仍可预览完好的已选行。不显示未分配区及其他实体，不补默认动作。
- 型号库完整通过本槽检查才可预览，坏库不返回行。仅预览各行本层内容，不自动叠加当前实体。预览行即使经 `effectiveCell` 查询也不能回落到下层，可通过专用只读行类型或行内预览标记阻止继承。
- 实体和应用行使用同一过滤规则。只显示 14 个普通键的实存有效普通动作、显式禁用及有效普通备注。语音占位（含模式切换）整格隐藏，动作和备注均为 `Absent/Missing`，无参数、文本或其他标记。损坏动作、`legacyOnly` 及无效备注分别隐藏其值。缺项保持缺失。不能通过原始语音表、`mic` 或隐藏格的相邻项取回受保护内容。

**预览容量。** 在开始每一段投影前更新当前阶段和来源槽。桌面与选择归 `Settings`，活动实体映射归 `Bindings`，应用库归 `Profiles`。任一段发生分配失败或明确的容量异常，立即丢弃整个临时预览，按实际段报告 `Project/Capacity`，不得沿用上一轮解码结束时的槽。保留其他槽已有错误，按输入顺序汇总。若该槽本身已有更早判定的错误，遵守每槽首错规则。错误收集预留三槽空间，失败时不复制原文或构造默认视图。以内部具名投影函数和同一路径的测试替身核对归属，不在公开 API 增加注入开关。

所有预览均无编辑或接收授权。T03b 确认修复后须重新获取三槽并严格解码。普通编辑拒绝只影响这一批，不清空已验证基准。

## 7. 构建、体积与验证 · AC-09

在 [004 的目标布局](../004-build-skeleton/plan.md)中由 `src/CMakeLists.txt` 显式登记静态库 `motedeck_config`，私有链接 `motedeck_core`、`motedeck_buttons`（仅普通键表）、`Qt5::Core`（实体摘要）。复用 004 编译选项、运行库、输出路径与符号约定。不修改根工程或入口，不让 core、buttons、services 及其现有测试新增 Qt 依赖。T03b 在 Service 侧组装。避免并行改写 005、006 也使用的 CMake 清单，按调度顺序基于最新内容追加并复核目标图。

`tests/CMakeLists.txt` 在已有测试开关内新增 `motedeck_config_tests`，私有链接配置库、`GTest::gtest_main` 和夹具所需 `Qt5::Core`。复用 004 的 `motedeck_configure_library` 和 `motedeck_add_test`，后者登记首个源文件，其余通过目标私有源列表补齐。沿用 `gtest_discover_tests`、`PRE_TEST`、发现与用例各 30 秒、前缀 `config.`。临时目录使用测试进程自己的随机根，发现时不读文件。生产库不依赖该夹具。

沿用 C++17、VS 2022 v143、CMake 3.24.2、Qt 5.13.2 MSVC x64 与测试专用 GoogleTest v1.14.0。保留原数字与重复键检查需要原文索引，不引入外部 JSON 库、Python、加密库或语音模块。静态库及测试程序不进入发布包。按[清单](tasks.md)核对同工具链 Release 文件及实际字节变化，T03b 链接后复核 Service 增量，完整包体和干净机由 [001 T08](../001-client-conventions/tasks.md) 验收。

### Unicode 数据来源和交付

Qt 5.13.2 源码 `qtbase/src/corelib/tools/qunicodetables_p.h` 采用 Unicode 10.0，`qtbase/util/unicode/main.cpp` 略过 F 折叠，`qutfcodec.cpp` 的默认 UTF-8 转换会跳过开头的签名。系统区域 API 的数据版本随系统变化。单独引入 ICU 或 Python 增加部署依赖。采用 [UCD 15.0.0 官方数据](https://www.unicode.org/Public/15.0.0/ucd/ReadMe.txt) 的精简静态表作为第三方数据，避免以上差异。

实施备料时一次性按下表原始字节核对 SHA-256，提取所列范围并把只读常量随 `src/config/` 私有实现交审。源数据可取核对过的本地副本或版本固定的官方文件。保留来源、版本、筛选条件、表项数及复核记录。普通构建、测试、启动与运行均不下载、生成或读取外部表，不增加工具或 DLL，不使用 Qt 私有头。

| 版本固定的原始文件 | 原始字节 SHA-256 | 提取和核查 |
| --- | --- | --- |
| [CaseFolding.txt](https://www.unicode.org/Public/15.0.0/ucd/CaseFolding.txt) | `CDD49E55EAE3BBF1F0A3F6580C974A0263CB86A6A08DAA10FBF705B4808A56F7` | 只取 C、F，共 1530 个源标量。输出长度 1、2、3 的条目分别为 1426、88、16。按源标量升序查找。 |
| [UnicodeData.txt](https://www.unicode.org/Public/15.0.0/ucd/UnicodeData.txt) | `806E9AED65037197F1EC85E12BE6E8CD870FC5608B4DE0FFFD990F689F376A73` | 取 680 个 `Nd` 的十进制值，核对连续十项的值为 0–9 后仅存 68 个起点。另核对第 2 节的空白集合与小写匹配范围。 |
| [SpecialCasing.txt](https://www.unicode.org/Public/15.0.0/ucd/SpecialCasing.txt) | `78B29C64B5840D25C11A9F31B665EE551B8A499ECA6C70D770FCAD7DD710F494` | 对照不依赖语言的特殊小写，尤其是 U+0130。只需核对，不分发原始文件。 |

表与配套材料注明 Unicode, Inc.、版本和提取改动，按[官方使用条款](https://www.unicode.org/terms_of_use.html)随附 [Unicode License v3](https://www.unicode.org/license.txt)。实施时在仓库 [THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md) 登记配置库用途、源链接和分发形式，原文放入 `THIRD_PARTY_LICENSES/Unicode-15.0.0/LICENSE.txt`，沿用[许可目录](../../THIRD_PARTY_LICENSES/README.md)交付，记录实际文本摘要。按每个折叠项四个 32 位标量估算，表和数字起点约 25 KiB，另有少量查找逻辑、许可和说明文本。现阶段单列静态库与文本实测增量，未链接的程序不计入表的预计增量。T03b 及发布验收再核对链接及随包文件。

第一阶段以纯函数和临时文件合成数据检查正常往返及保护分支。第二阶段 T14、T16 单列极限、外部变更、事务中断与运行时混合手势，第三阶段再联调语音。此库没有独立实机步骤，不能替代 T05、T08、T11 的桌面、真实输入或设备检查。

## 8. 独立修复 F · 实体键的返回与容量错误 · AC-10 至 AC-13

### 缺陷定位和接口边界

`src/config/entity_key.cpp` 的两个入口原先在 `try` 内返回临时 `EntityKey`，由 `std::variant<EntityKey, Issue>` 转换构造结果。MSVC v143 的 Debug 字符串移动构造经 `basic_string::_Alloc_proxy` 分配迭代器代理，分配抛出时先越过 `noexcept` 边界并终止进程。外层的 `bad_alloc` 捕获无法处理这一条路径。库级复现把返回纯右值直接绑定到 `const EntityKeyResult&`，栈从入口经转换构造、实体键移动进入字符串代理，不含发现模块。测试不能在接收端引入额外一次结果移动。

维持 `entity_key.h` 中聚合 `EntityKey`、结果类型、取值顺序和按值返回的签名，`documents.h` 的 `Issue` 不变。成功给出独立持有的键，错误均为无文件槽的 `Stage::Validate`，原因区分 `InvalidSelection`、`InvalidContainer`、`Capacity`。按 012 设备发现方案第 2、6 节及 A7，已存键请求、配对容器匹配、HID 容器处理分别将容量错误交给 `Request`、`Match`、`Container` 阶段，无系统错误码。该映射、停止本轮及拒绝部分结果由调用方负责，007 不引入 012、设备枚举、日志或持久状态。

### 结果构造与恢复

1. 保留不分配的 `validEntityKey` 和 `uuidBytes` 校验、保留值检查及原拒绝顺序。合法键直接借用输入视图。合法容器沿用前缀及其一个结束零字节、16 字节网络序和既有 Qt SHA-256 计算。在原 `try` 内具名持有 `toHex()` 返回的 `QByteArray`，以指针和显式长度提供视图，直到结果构造结束。避免把 Qt 返回的临时 `std::string` 移入结果。
2. 两条成功路径在各自 `try` 内直接返回同一文件私有具名函数的 `EntityKeyResult` 纯右值。函数接收已校验的 64 字节视图，允许异常向外传播。用指针和长度直接构造 `std::string` 纯右值初始化局部 `const EntityKey` 的成员。直接返回 `EntityKeyResult` 纯右值，以 `std::in_place_type<EntityKey>` 和这个 **const 左值** 在结果内复制构造实体键。C++17 同型纯右值直接构造最终对象。两次有界字符串构造均可抛出，代价为每次成功多复制一次 64 字节键并短暂持有两份。
3. 不依赖具名返回值优化，不移动实体键或具名结果，不走会在 `noexcept` 内分配的默认构造再赋值。保持编译选项、迭代器检查和 Qt 版本。比起改公开聚合构造器或改用固定数组，此方案只动一个实现文件，调用方无需变更。
4. 已建的临时资源由栈展开释放。现有两处 `catch (const std::bad_alloc&)` 直接构造只含无槽、阶段和原因的错误，无分配、格式化、回退假键或内部重试。下次调用重新计算。测试只控制链接到测试程序的普通 C++ 分配，Qt DLL 中若有可传播的同类异常仍由原捕获处理。真实系统耗尽、跨 DLL 拦截、调用方接收后的额外移动均不在该证明内。

### 回归隔离与成本

仅在现有 `BUILD_TESTING` 分支的 `tests/CMakeLists.txt` 用 `motedeck_add_test` 注册 `motedeck_config_entity_allocation_tests`、`tests/config/entity_key_allocation_tests.cpp`（相对 tests 目录去掉 `tests/`）和前缀 `config.`。沿用 `PRE_TEST`、超时、运行库、GoogleTest 及 Qt 部署约定，直接链接 `GTest::gtest_main`、`motedeck_config`、`Qt5::Core`。独立进程使替换分配函数不影响原配置测试、其他进程或产品。使用已有工具链和依赖，无新包、DbgHelp、生产故障入口、随包测试文件或新增运行库。F05 单列测试程序、静态库及实际链接程序的 Release 增量。

仅在这一测试翻译单元成对替换普通标量和数组的 `operator new` 及带大小、无大小的 `delete`。采用匹配的分配释放、零长度处理和无递归的线程局部定长状态。每次只在当前线程一次库调用内统计，按零基索引抛出一次 `std::bad_alloc` 并记录实际命中，计数模式不抛。先备好输入与预期，直接绑定返回结果的 const 引用后立即撤防，任何异常出口由具名 RAII 守卫撤防。测试期间临时终止处理器仅以固定码 14 退出，正常及异常返回恢复原处理器。禁止在受控区内进行断言、字符串拼接、日志、三目接收、复制结果、赋值或额外移动。发现测试时不启动故障注入。断言逐项核对键值或槽、阶段、原因，失败只打印枚举、索引和计数等非身份信息。按 F 的复现和恢复矩阵验证，不需实机。
