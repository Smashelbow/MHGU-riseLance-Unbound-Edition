# riseLance: Unbound Edition

> 自由长枪 · 想接就接，操作随心

MHGU（Monster Hunter Generations Ultimate / XX）Recomp 的长枪大修。  
以 Bawts（GitHub 当前账号 **SolinLune**）的 [MHGU-Mod · 曙光长枪 P13](https://github.com/SolinLune/MHGU-Mod) 为上游继续开发，把《怪物猎人 崛起：曙光》的长枪动作、红蓝书和狩技带进 MHGU，并围绕“想接就接、输入顺手”重做大量连携与手感。

- 游戏：MHGU / XX 1.4.0
- 环境：MHGU Recomp（Forge 2.0.0 ABI）；主要在 Android Recomp 实机验证，PC Recomp 未实测
- 插件显示名 / 安装目录：`riseLance: Unbound Edition` / `riseLance_unbound_edition`（NRO：`rise_lance_preview.nro`）
- 当前版本：**2.0.227**（2.0.226 全部内容 + 冲天突刺/流转突刺期间防风压防震；仍为日志开启测试版）
- 仓库：<https://github.com/Smashelbow/MHGU-riseLance-Unbound-Edition>
- 最新 Release：<https://github.com/Smashelbow/MHGU-riseLance-Unbound-Edition/releases/latest>
- 完整改动记录：[说明.txt](说明.txt)

> 本仓库是社区派生分支，不是上游官方仓库，也不代表原作者或 Capcom 的立场。

## 设计主张：先让操作舒服，再谈平衡

这个项目不把“会不会太强”当成限制手感的前置条件。优先级是：

1. 先把和《崛起：曙光》不一致的地方修对；
2. 再让玩家想接的动作确实能接出来；
3. 让输入、预输入、取消、朝向和移动尽量顺滑、可预期；
4. 最后才谈数值与平衡。

操作舒服、有乐趣是前提。如果一套跟手的动作让怪物显得不够强，那应该从怪物或任务强度那一侧解决，而不是把输入延迟、派生限制和卡手感重新加回来。平衡不该建立在“操作不顺手”上。

## 上游与致谢

- **原作者**：Bawts（GitHub 账号现显示为 **SolinLune**）
- **上游仓库**：<https://github.com/SolinLune/MHGU-Mod>
- **基底**：上游「曙光长枪」**P13**
- **对应提交**：`597c7d31aa67233be952427a057049e3134b70a4`（2026-12-24，作者 Bawts）
- 上游提供的曙光动作/狩技/红蓝书框架、P13 双终结刺等基础保留；本分支在此基础上继续修 bug、扩展派生与调整手感。

上游仓库当前**未声明开源许可证**。本仓库不擅自给上游代码、动作数据和资源重新授权；这些部分的权利仍归原作者及其来源方。这里只维护本分支的改动、说明和发布包。若原作者要求调整署名或移除内容，会配合处理。

## 具体改动

以下是本分支相对上游 P13 的主要改动，完整逐版本记录见 [说明.txt](说明.txt)。

### 1. 派生自由化：把“能接”从列表限制变成动作状态

- 大多数地面动作不再是“只准接某几招”的白名单，而是按动作自己的预输入和取消节点接入统一的 follow 流程；攻击、垫步、防御冲刺、盾击/盾撞、防御刺、人车、横扫、狩技、收刀、切书等都能尽可能互相接续。
- **横扫 / 人车不再靠单面隐藏等待**：单按 X/A/ZR+X/ZR+A 立即出原动作，不人为拖慢；第二颗脸键晚到时，在当前动作状态里取消并转换。
  - X+A 横扫：X 已起平刺、A 在预输入前到齐时，当帧取消为 CHARGE；预输入后按正常缓存到 F32。
  - ZR+X+A 人车：先起平刺/上刺、另一面在预输入前补齐时，当帧取消为当前书人车。
- **防御冲刺接人车**：
  - 冲刺步 F0～F5 保持早和弦当帧取消；
  - F14 起完整 ZR+X+A 与普通 X/A 使用同一预输入，缓存到 F35/F36 释放；
  - 已误出盾击/飞身跃入后，完整人车和弦仍可在其预输入前当帧转人车。
- **腾空刺落地后续**：落地后可接任意 follow 动作（普攻、垫步、防御、盾撞、冲刺步、人车、横扫、防御刺、反击、收刀等）；所有动作从 0x596 空中突刺 F14 / 0x595 落地全段接收预输入，统一在 F32 执行，落地 F12 不再清掉队列。仍不自动补第二段 `LAND_THRUST`。
- **空中人车持续攻击判定**：原版突进中 B+前起跳后，0x598 的空中人车段持续启用 Rise「空中突进」的切割判定（GU HDP 第 8 行，基础 MV 11 → 本 mod 的统一 9，hit-stop 4）；按 X/A 仍正常接原版 0x596 空中刺，不叠加两份命中。2.0.226 修复了首次 B 跳由原版引擎直接进入 0x598、没有设置空中命中标记导致判定从未启动的问题；下台阶/腾空触发的 0x597→0x596 链不受影响。
- **垫步 / 冲刺步耐力**：两者都改用原生即时扣耐入口，每次消耗 **160**（满 600 约可垫 3.75 次）；动作期间把耐力钳在扣后上限，不再一边移动一边回耐，结束后恢复。其它动作耐力未改。
- **冲天 / 流转 防风压防震**：冲天突刺（从起跳到落地收招）与流转突刺（含方向拉拽段和终结段）期间，拒绝原版风压受控动作 `0x40:0x02/0x03、0x10/0x11/0x12` 和震倒反应 `0x40:0x13/0x14`；普通受击/击飞、咆哮、眩晕、连打解除不受影响。日志会记 `art wind/tremor immunity`，其它 `group 0x40` 动作在狩技期间会记 `art other group0x40 reaction allowed` 供核对。
- **前垫步上不高台阶**：高台阶减速判定跳过起步加速期（F10 前不把垫步初始低速累计为撞台阶），避免还没到台阶就在 F2~F8 过早触发原版 137 后掉落；真正顶住台阶时 F10 后仍会触发攀爬。原地被台阶完全挡住、单帧位移连 1.5 都不到的垫步，也会在 F10 武装探测并在 F11 慢帧累计后接原版 137，不再等到垫步结束走路才上去。`DASH_F / TACKLE` 等非垫步判定不变。
- **垫步接防御冲刺**：早段保持连携态相对方向；只有垫步动画视觉收尾段才改为自由态，按左摇杆方向走 DASH_F。先 ZR 进入精防、再按 X 的情况也使用同一个视觉尾段分界；早段不会误变自由。
- **任意动作接精防**：通过统一的 guard 入口进入精准防御，左摇杆可选择精防朝向；区分空精防与成功精防的重按窗口，不破坏原来的连携朝向。
- **空精防后再点 ZR**：空精防交回举盾移动/guard busy 过渡的短窗口内，新的 ZR 点按会重新进入精防，不再被 guard busy 拦截；普通格挡硬直的 12 帧保护不变。
- **盾牌冲锋接终结刺**：按 A 出终结刺时的入口转向限角从 ±30° 收紧到 **±15°**，与盾击入口一致；盾牌冲锋途中的持续转向速度不变。
- **切书 / 切书跳步后狩技**：交换动画期间按下的 ZL+X / ZL+A 会先缓冲，不再被交换动作的忙状态吞掉；在拔刀交换 F76、收刀交换 F70、切书跳步 F66 的取消节点自动释放。
- **切书跳步结束抽搐修复**：侧向跳步末帧已在动画中完成 ±90° 转身，自然结束时不再让旧交换片段与 idle 交叉淡化把转身叠加一次；拔刀侧跳同帧切 idle，前后跳保持原过渡。
- **力量防御转向抽搐修复**：左右转向片段会按实际时长完整播放；不再因导入动作首帧的“已结束”状态每帧在循环与转向间来回切换。转向结束接回循环时使用无混合直接切换（转向末帧除 Root 45° 外与循环首帧身体姿态重合），避免旧的 12 帧淡化把 45° 再拧回去。
- **绝对回避 / 绝对准备**：收刀状态也能用 ZL+X / ZL+A 发动，按左摇杆方向位移；后续 X 方向拔刀攻击、ZR 方向直出拔刀防御（按书普通/精防）继续可用。
- **两种人车都按当前书独立选择**：红/蓝书第三项各自可选「盾牌冲锋」或「原版突进」，不强行统一。

### 2. 对齐《崛起：曙光》的机制

- 红蓝书各有独立设置：精准防御/普通防御、盾撞/防御冲刺、盾牌冲锋/突进、两槽狩技；通过 `ZL+X+A` 切书，设置与狩技各自保存在 `savedata:/`。
- 力量防御每 60Hz 帧扣 3.0 耐力（约 180/秒，满 600 约 3.3 秒见底），耗尽后退出；防御蓄力特效只播放一次，不再循环。
- 狩技自动充能：锚泊蓄能 20 秒、流转/冲天 15 秒、绝对回避 10 秒、绝对准备 15 秒。
- 修复高充能时命中反复触发“满槽音效”的问题：超出当前狩技需求的充能保存在隐藏槽，可见 `ART_POINTS` 不超过 `ART_REQUIRED`，切书/使用后正确同步/清空。
- 修复未拔刀时防御起手、拔刀防御转精防、防御取消、收盾、盾撞/防御冲刺选择等路径中的原生状态机覆盖问题。
- 保留 P13 的曙光双终结刺动作与数值，以及导入的曙光长枪动作/盾牌冲锋/狩技基础。

### 3. 手感与响应

- **减少不必要的输入延迟**：人车/横扫取消单面隐藏等待；预输入尽量贴近动作自身窗口，不用“先藏键等另一键”解决和弦。
- **攻击方向**：平刺/上刺/连续刺、跳刺、绝对艺术及其拔刀派生都可用左摇杆控制方向；盾牌冲锋保留有限的转向速度。
- **空中突刺的 ZR+X/A**：只作为落地 follow（防御/盾撞/冲刺步等）记录，不再触发空中瞄准改向；没有 ZR 的普通 X/A 仍保留首次瞄准一次。
- **移动与地形**：
  - 垫步、后撤步、防御冲刺、盾撞遇到台阶/悬崖时改用对应的原生落差或腾空处理；
  - 后垫步（HOP_B/HOP_LONG）在脚下 10–50 单位悬空、且移动方向前方出现 >30 单位下降时立即转入自然下落，不再站在空中播完整段；
  - 后垫步转入自然下落时会沿后垫步移动方向补一个小位移（台阶边缘固定 24 单位；前方下坡按探测距离动态，最多 40 单位），让角色先离开踏面再落，不再看起来还踩着台阶就掉下；
  - 拔刀攻击/绝对艺术接出的下台阶攻击也会在落差前转入正确腾空；
  - 冲刺步上台阶、切书闪避、收尾 B 键等路径修复漏动作和误动作。
  - 连续坡面不再被“高台阶/悬崖”探针误判：探测会检查到候选点之间是否存在连续
    中间地面；真实台阶/落崖仍按原逻辑处理，不会把普通上/下坡触发成腾空。
- **落地**：冲刺步跳跃落地不再自动补一段地面刺；同时静音原版自动补上的地面刺武器音，避免多余音效。
- **输入冲突与残留**：修复骑乘结束/切书后残留脸键触发错误人车、切书期间串招、ZL+X 与 ZL+X+A 误判、防御冲刺/垫步中切书和取消节点的边界问题。

## 安装

1. 从 [Releases](https://github.com/Smashelbow/MHGU-riseLance-Unbound-Edition/releases/latest) 下载 `riseLance_unbound_edition.zip`。
2. 解压到游戏 `mods` 目录，保持以下结构：

   ```text
   mods/riseLance_unbound_edition/说明.txt
   mods/riseLance_unbound_edition/romfs/nativeNX/plugins/rise_lance_preview.nro
   mods/riseLance_unbound_edition/romfs/nativeNX/arc/forge/rise_lance_preview.arc
   mods/riseLance_unbound_edition/romfs/nativeNX/arc/forge/rise_lance_audio.arc
   mods/riseLance_unbound_edition/romfs/nativeNX/arc/forge/rise_lance_rise_audio.arc
   mods/riseLance_unbound_edition/romfs/nativeNX/arc/forge/rise_lance_vfx_std.arc
   mods/riseLance_unbound_edition/romfs/nativeNX/arc/forge/rise_lance_vfx_data.arc
   ```

   Android 常见路径为 `/storage/emulated/0/gu/mods/riseLance_unbound_edition/`。

3. 如果设备上还有旧的 `mods/lance` 或 `mods/riseLance`，请移除，避免两个同名长枪 NRO 同时加载。
4. **NRO 与五个 ARC 必须一起更新**；不要只替换 NRO，也不要把本包和其他会改长枪动作的 NRO 叠加。
5. 完全退出并重启游戏。之后在游戏内选择「曙光风格」，用红蓝书设置页配置两本书。

红蓝书、武器设置和狩技分别写入 `savedata:/rise_lance_options.bin`、`savedata:/rise_lance_book_arts.bin`、`savedata:/rise_lance_preview.bin`；升级前建议自行备份。旧版 `savedata:/rise_lance_arts.bin` 会在首次升级时继承两槽狩技。

## 启动与日志确认

**默认构建（未加 `--logs`）从 2.0.225 起不输出任何 `[rise-lance]` 日志**（`forge_log` 调用在编译期移除，
静默 NRO 520,192 字节）；正式版不会再打印启动日志行，这是有意关闭而不是没加载。

**2.0.226 / 2.0.227 是为了复现「悬崖上用切书跳步没触发跳崖」特意用
`python build_lance.py --logs`（`-DLANCE_VERBOSE_LOGS=1`）构建的日志版**，所以这个版本的
`[rise-lance]` 日志已重新打开，启动会看到：

```text
[rise-lance] riseLance Unbound build 2.0.227 loaded: base=0x00200000
```

版本可在 Forge 插件列表查看 ABI 2.0.227，模块 id 为 `MHGU.Lance.P13.zrguard227`。
日志版常用功能日志：

```text
# 收刀发动绝对回避/绝对准备
[rise-lance] art start: slot=... id=1 absolute sheathed=1

# 垫步视觉尾段自由冲刺步
[rise-lance] hop tail guard dash -> free direction: ...
[rise-lance] hop tail->JUST guard dash -> free direction: ...

# 防御冲刺中完整人车预输入 / 迟到和弦转换
[rise-lance] guard dash human cart pre-input buffered: ...
[rise-lance] guard dash follow-up human cart chord -> immediate: ...
```

完整日志说明与全部历史改动记录在 [说明.txt](说明.txt)。

## 已知限制 / 仍在验证的内容

- 本分支仍在做长时间实机游玩验证；发现问题会继续发新版本，欢迎带日志反馈。
- 上游 P13 的一些未完成范围仍然存在：空中盾牌冲锋没有独立入口；冲天突刺的大高差落下分支未完整接入；锚泊蓄能档位按 GU 防御数据近似；部分后续数值/演出仍沿用 GU 或近似值。
- 一个已记录但尚未修的旧问题：防御抬起时**按住 L** 再按 ZR+X+A，可能走原版 16:17 防御反击而不是人车；普通松开 L 的输入路径已正常。
- 本仓库面向 MHGU Recomp / Forge 2.0.0；其他环境、PC Recomp 未实机验证。

## 仓库结构

```text
README.md             这份项目介绍
NOTICE.md             上游署名与许可状态
说明.txt              完整版本历史、机制说明、哈希与日志
romfs/                可直接放入 mods/riseLance_unbound_edition/ 的运行文件
source/               本分支源码与生成头文件、测试/构建脚本
```

`source/` 不是自包含工程：构建还需要 MHGU 1.4.0 的 exefs/main、`w03.arc`、Rise-Sunbreak ROM 动作数据、Forge/长枪参考插件和本机制作工具链；这些依赖不随本仓库分发。相关结构可参考上游的 [开发交接文档](https://github.com/SolinLune/MHGU-Mod/blob/main/曙光长枪/文档/开发交接.md)。

## License / Attribution

本仓库不声明新的开源许可证，也不对上游代码、动作数据、音频/特效资源和游戏资产重新授权。上游「曙光长枪 P13」及其素材的权利属于原作者及其来源方。这里仅保存本分支的改动、说明与发布产物；详见 [NOTICE.md](NOTICE.md)。

---

## English summary

**riseLance: Unbound Edition** is a community continuation of Bawts/SolinLune's **MHGU-Mod / 曙光长枪 P13**, bringing Sunbreak-style Lance to Monster Hunter Generations Ultimate (MHGU / XX) on Recomp/Forge. It keeps the Rise-inspired guard, shield-charge/human-cart, Red/Blue book switcher, and two-slot Hunter Arts framework, then expands it with freer action chaining, responsive input handling, and a long list of combat-feel and state-machine fixes.

The project priority is **comfortable, expressive controls before numerical balance**: fix Rise mismatches first, make intended follow-ups actually connect, remove needless input latency, and only then discuss balance. If smoother controls make monsters feel weak, that is a monster/quest-strength issue, not a reason to put delays and arbitrary restrictions back into the controls.

The upstream author is **Bawts** (current GitHub account **SolinLune**). This is an unofficial derivative repository and not an official upstream release. The upstream repository currently declares no open-source license; no new license is claimed here for upstream code or assets. See [NOTICE.md](NOTICE.md).
