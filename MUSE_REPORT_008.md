# MUSE_REPORT_008 — RM69390 / NT72325 未解问题专项研究

日期：2026-12-30。只读静态分析，未改分区、未写 sysfs/procfs/寄存器/DCS/SPI、未激活 150Hz、DS 未调用。不重复 Task 001–007 已有结论，本报告只写新增证据与未解项收窄。

## 1. 研究范围与最终问题

1. RM69390 内部 OSC/PLL/OTP 是否存在超过 144Hz 的能力。
2. RM69390 面板物理刷新率上限。
3. NT72325 请求 150Hz 时的内部状态。
4. 系统接受 150Hz 而实测停约 144Hz 的原因。

## 2. 使用文件及 SHA256

| 文件 | SHA-256 |
|---|---|
| msm_drm.ko | 7fffa6717d95b47ddd6c151ec23008163fb376f2be1702217ba8e5cbf66122b3 |
| vivo_display.ko | 8a2d01b62be26777530e407d14985b18c3a7660e723014fe326f8ddec2b570ff |
| dtbo_1_0lw8.img | 063cc46121c7d4a2ff5db692774a7a1a3cc1a57119570ac5202bfbe913efc84d |
| dtbo-entry24.dtb | d9d75d1c4f009d37948a58b54b8ac86f116c9f77ebab0ad90484b76b8102f023 |
| dtbo-entry25.dtb | df6c06bab43aad59a5efe021fc2efa9e117f92e04e7c71dbfb14617e02edab09 |
| dtbo-entry26.dtb | 5bda950fb8060dda9819f37c701ace9c8f1d8495881318d3277898765236cce9 |
| vendor.novatek.hardware.visdisplaysrv@1.0-impl.so（本地副本） | 32db899a152fdca6ece33dcac52ad2c6c6d9fd673e3da86ce43740bfa6faa1a2 |

标注：FACT 直接证据；INFERENCE 推导；UNKNOWN 无证据；NOT TESTED 未验证。异型号材料不搬值、不当本型号。

## 3. 结论摘要（本轮新增）

- FACT：DVT3 init 五页 FE82/FE5A/FE85/FE98/FE4A 四档逐字节相同（FE98 仅 60 档尾 cb 不同），无随帧率字段；f1a3/fbaa 不在 init、只在 res-switch。五页语义 UNKNOWN，查无 RM69390 手册。
- FACT：NT72325 真读回面齐全但无一含 TX 帧率/扫描率字段；setIoctlUseCase 仅 2 调用点、其一为死路径；三文件无隐藏 150 表。
- FACT：PHY 为 qcom,dsi-phy-v7.2 + dsi_pll_3nm；cmd 切档不走 dynamic_refresh/update_phy_timings 重算；set_link_frequencies 只记账、byte/pixel clk set_rate 为 stub，host_cfg 回读不证明 PLL 变频；PLL lock 有硬件轮询与 recalc 只读证据面。
- FACT（公开规格）：iQOO 13 BOE Q10 1–144Hz，公开规格无 150 背书；模组物理上限 UNKNOWN。
- INFERENCE：干净锁约 144.9 仍最像配置层无 150 表示；OSC/PLL/OTP 与物理上限本轮无新证据可证实或排除。

---

# Task008 A+B+E 只读静态研究（RM69390 / BOE DVT3）

日期：2026-12-30。范围：A init payload 提取/四档/DVT1 vs DVT3/公开寄存器语义；B RM69390 OSC/PLL/OTP 独立调查；E BOE 面板物理规格 web 检索。
约束执行：只读解析本地 dtb 与公开网页；未改分区、未写硬件寄存器、未切换刷新率、DS 未调用。
标注：**FACT** 直接证据；**INFERENCE** 由事实推导；**UNKNOWN** 材料内无证据；**NOT TESTED** 未验证。异型号材料单列，**不把 RM69380 当 RM69390**，不搬寄存器值。

材料先读：`~/workspace/vivo-screen-oc/ANALYSIS.md`、`research-repo/MUSE_REPORT_006.md`、`research-repo/MUSE_REPORT_007.md`、`research-repo/evidence-dvt1-dvt3.md`、`panel24.txt`（base 节点、非 dvt3，仅背景，evidence §0 已修正）。
原始字节：`~/workspace/vivo-screen-oc/dtbo-entry24.dtb` 909,784 B，SHA-256 `d9d75d1c4f009d37948a58b54b8ac86f116c9f77ebab0ad90484b76b8102f023`；entry25/26 中 dvt1/dvt3 子树与 entry24 逐字节一致（evidence §0），故以 entry24 为准。下文 file_off 均为 entry24.dtb 内绝对文件偏移（属性值偏移 + 命令在属性内偏移）；命令格式 7B 头 `dtype,last,vc,ack,wait,dlen_hi,dlen_lo` + payload。页归属 = 最近一次 `fe XX`（2B payload）之后，`fe XX` 本身计入该页条数。完整逐条 dump（含每条 file_off/prop_off）另存 `/tmp/task008-payloads-dvt3-144.txt`（643 行，含 dvt1 对照页）与提取日志 `/tmp/task008-extract.txt`。

激活变体（引用既有实机记录，本轮未复测）：**FACT（既有记录）** bootargs `msm_drm.dsi_display0=qcom,mdss_dsi_pd2408_boe_rm69390_144hz_wqhd_plus_dsc_cmd_dvt3`、lcm_software_id=0x82（ANALYSIS.md；dvt3 lcmid-sequence 含 (48,130)=0x30→0x82，根节点属性 file_off=0x7bb8c）。

## 结论摘要

- **FACT**：DVT3 init 四档（wqhd 60/90/120/144）全部差异只有 cb/bc/8a 与 60/120 档多插 `fe44;497c3e`；FE82/FE5A/FE85/FE98（除尾部 cb 一格）/FE4A 五页 payload 序列四档逐字节相同（哈希见 §A2）。这五页不含随帧率档变化的字段；若含 OSC/PLL 静态标定，也是四档共用一份，与档位无关（与 007 §3 一致，本轮逐页哈希复核）。
- **FACT**：FE82/FE5A/FE85 三页 DVT1 init 中完全缺失，DVT3 独有；FE98/FE4A 两变体都有但内容不同（FE98 25 vs 17 条、FE4A 155 vs 135 条）。C6/BC/8A/CB 在 init 内均多处出现、页上下文不同，不能只看寄存器字节认语义；真正随档变的只有 fe98 页尾 cb、fe00 页 bc/8a 三格。
- **FACT**：`0200` 在 DVT3 init 内出现 2 次（fe82 页内 1 次、fe00 页尾段 1 次），`f1a3`/`fbaa` 在 DVT3 init 内 **0 次**——二者只在 res-switch 出现（fbaa 带 wait）。把三者当 init 寄存器组是错位。
- **UNKNOWN**：FE82/FE5A/FE85/FE98/FE4A 各页及 C6/BC/CB/0200/F1A3/FBAA 的寄存器语义。公开渠道查无 RM69390 数据手册/寄存器表（本轮检索只命中 RM69090/RM69330/RM69092/RM690C0 等异型号与 RM69380 内核补丁），不猜。
- **UNKNOWN**：RM69390 OSC/PLL/OTP 寄存器图、熔丝状态、物理上限。已证实的只有本机配置层封顶 144（006/007）与 panel_set_osc 为布尔开关、无频率参数入口（006 §4）。
- **FACT（公开规格）**：本机 V2408A/pd2408 = iQOO 13，BOE Q10 发光材料、6.82" 3168×1440、8T LTPO、1–144Hz、510ppi、1800nit 全局/4500nit 局部峰值、2592Hz PWM。公开规格最高只到 144Hz，无 150Hz 物理规格背书；面板物理上限仍 UNKNOWN。

---

## A. DVT3 init payload 提取与对比

### A1. 属性定位（文件偏移来源）

节点：`/fragment@84/__overlay__/qcom,mdss_mdp@ae00000/qcom,mdss_dsi_pd2408_boe_rm69390_144hz_wqhd_plus_dsc_cmd_dvt3/qcom,mdss-dsi-display-timings/timing@wqhd_{60,90,120,144}`（dvt1 同路径换 `_dvt1`）。

| 变体/档 | on-command 属性 file_off | 字节/条数 | 属性 SHA-256（前16） |
|---|---|---|---|
| dvt3 60 | 0x82870 | 11100 B / 823 | a9b2abffad5adadc |
| dvt3 90 | 0x7f5d0 | 11081 B / 821 | 775cf9e7f8df4331 |
| dvt3 120 | 0x7c330 | 11100 B / 823 | a0ecc8ac987e5845 |
| dvt3 144 | 0x85b00 | 11081 B / 821 | f54e29858743de0b |
| dvt1 60 | 0x75b54 | 3368 B / 360 | 2f1f8ff741d64863 |
| dvt1 90 | 0x7481c | 3349 B / 358 | 80a89edac3a64aa5 |
| dvt1 120 | 0x734d0 | 3368 B / 360 | b3234104bee960d4 |
| dvt1 144 | 0x76e90 | 3349 B / 358 | abc8c96d486022bf |

**FACT**：全部命令属性整除解码无残尾；目标五页内每条 payload 均为 2B、dtype=0x39、wait=0。

### A2. 五页提取（DVT3 wqhd_144 为基准，四档哈希）

页序列哈希 = 该页全部 payload（含页选本身）以 `|` 连接后 SHA-256 前 16 位。四档同哈希即逐字节相同。

| 页 | 条数（含页选） | 非页选条数 | idx 范围（144档） | file_off 范围（144档，首条头–末条尾） | 四档序列哈希 |
|---|---|---|---|---|---|
| FE82 | 186 | 182（页选出现4次） | 227–454（与 FE85 等交错，见 runs） | 0x8637a–0x86b7e | f8fb7e0520753cd7（四档同） |
| FE5A | 71 | 70（页选1次） | 520–590 连续 | 0x878fb–0x87b7a | 5f0b03624c75944a（四档同） |
| FE85 | 34 | 33（页选1次） | 242–275 连续 | 0x86401–0x86533 | 6dda381152a750d3（四档同） |
| FE98 | 25 | 19（页选6次） | 112–592（多段） | 0x85f6f–0x87b8c | aa7755e188182dfe（90/120/144同）；60档 3fe68abf03f799d6（仅尾 cb02 差） |
| FE4A | 155 | 153（页选2次） | 506–736（两段） | 0x8787d–0x8809c | cd08455e52fcddda（四档同） |

**FACT** 连续段（run）结构，144 档：FE82 分 4 段 idx227–241（15条）→ FE85 idx242–275（34条，嵌在 FE82 两段之间）→ FE82 idx276–300（25条）→（fe40/fee8/fe53 短段）→ FE82 idx309–452（144条）→ FE82 idx453–454（`fe82;00d0`）。FE4A 分两段 idx506–519（14条）→ FE5A idx520–590 → fe98/fe00 短段 → FE4A idx596–736（141条）。FE98 分 6 段 idx112–119、124–125、141–142、147–148、497–505、591–592（尾段 `fe98;cb01` 紧贴 `fe00;bc01;8a10`）。

**FACT** 完整 payload 序列（DVT3 144，四档除 FE98 尾 cb 外相同）：

- FE82（186）：`fe82 0050 0100 0200 0300 0520 0610 0700 0820 0900 0a20 0b00 0c0a 0dff 0e00 fe82 4ec0 4f14 5068 511e 5205 53a0 c800 c940 ca00 cb88 cc00 cd00 ce00 cf02 d000 d100 d25a d3b4 d40f d55a d6ff d7ff d8ff d9ff fe82 5c00 5d04 5e08 5f10 6018 6120 6230 6340 6450 6560 6680 67a0 68c0 69e0 6aff 6f40 7000 7140 7200 7320 7400 7520 7600 7720 7800 7910 7a00 7b10 7c00 7d10 7e00 7f10 8000 8108 8200 8308 8400 8508 8600 8708 8800 8908 8a42 da08 db88 c602 c7c4 dc00 dd02 de02 df78 e005 e15e e207 e3a6 5407 55a7 560a 5816 591b 5a77 e401 e5a0 ea00 e601 e761 e801 e9c0 4604 47ff 48ff 4901 4aa4 4b00 4c3a ec00 ed17 ee2e ef45 f05c eb03 f217 f32e f445 c400 c5b8 9700 980b 9916 9a21 f5e4 f678 f7f0 f868 f9e0 8f7e 8f7e 2420 2500 9000 9100 9200 9300 9400 9500 9600 1004 2031 210e 220e 230e 2701 2600 1100 1204 1308 1410 1518 1620 1730 1840 1950 1a60 1b80 1ca0 1dc0 1ee0 1fff 2800 2909 2a09 2b10 2d18 2f20 3030 3140 3250 3360 3480 35a0 36c0 37e0 38ff fe82 00d0`
- FE5A（71）：`fe5a 00fe 014a 02f2 0301 04ff 0501 0601 07fe 0842 0919 0a33 0b1a 0ccd 0d23 0e0d 0f24 1032 113b 1274 133d 1434 153f 160d 17fe 1898 19c6 1a0c 1bc7 1cd4 1dfe 1e4a 1ff2 2000 21fe 2200 30fe 314a 32f2 3301 34ff 3501 3601 37fe 3842 3919 3a9b 3b1a 3dd1 3f23 4011 4124 429a 433b 4474 453d 469c 473f 4811 49fe 4a98 4bc6 4c11 4dc7 4e3c 4ffe 504a 51f2 5200 53fe 5400`
- FE85（34）：`fe85 d301 d43c d501 d6af d7d3 d823 d90a da0b db55 dc12 dd0b de8c dfbb e0bc e1dd e20c e30c e4ff e50c e60c e7ff e80c e90c eaff eb0c ec0c edff ee0c ef0c f0ff f20c f4ff f5ff`
- FE98（25）：`fe98 c48a 020d 0338 c60c c7d4 cb01 ce48 fe98 2f00 fe98 0d40 fe98 3100 fe98 bd0c bed3 bfd0 c038 c140 c209 c301 cd25 fe98 cb01`（60 档末条 cb02）
- FE4A（155）：`fe4a 020f 35bc 3600 3701 3800 395a 3a23 3bbc 3d00 3f02 4030 415a 4223 fe4a 010f 4a60 1b02 1c00 1d01 1e60 1f4a 203f 2102 2200 2300 24a0 254a 263f 60ff 6101 6201 63fe 64d2 6597 6600 67fe 6840 69b6 6a52 6bfe 6c98 6d21 6e00 6ffe 7040 710d 725c 730e 745c 750f 765c 7715 78e4 7916 7a7c 7b1a 7c7c 7d1b 7e7c 7f1c 807c 81fe 8200 832a 8400 85b0 8601 872a 8800 89b0 8a02 8b2a 8c04 8db0 8e03 8f2a 9037 912b 9200 93b0 9401 952b 9600 97b0 9802 992b 9a09 9bb0 9c03 9d2b 9e47 a0ff a201 a301 a4fe a5d2 a697 a708 a9fe aa40 abb6 ac12 adfe ae98 af21 b008 b1fe b240 b30d b460 b50e b660 b70f b860 b915 bae0 bb16 bc78 bd1a be78 bf1b c078 c11c c278 c3fe c400 c52a c600 c7b0 c801 c92a ca00 cbb0 cc02 cd2a ce05 cfb0 d003 d12a d29f d32b d400 d5b0 d601 d72b d800 d9b0 da02 db2b dc0c ddb0 de03 df2b e05f`

**INFERENCE**：FE5A 呈两组近重复结构（00–22 与 30–54 地址段、值多处相同如 00fe/30fe、014a/314a），FE82/FE4A 呈地址递增的表状结构——形态像标定/补偿表，但语义 UNKNOWN，不定性（沿用 evidence §4 口径）。

### A3. C6/BC/8A/CB/0200/F1A3/FBAA 在 DVT3 init 内的全部出现

**FACT**（144 档，idx/页/payload/file_off；四档仅标注随档变者）：

| 寄存器字节 | init 内出现（页上下文） | 随档变化 |
|---|---|---|
| C6 | idx116 fe98 `c60c` @0x85f93；idx355 fe82 `c602` @0x867fa；idx710 fe4a `c600` @0x87fa9 | 四档全同（值与位置同构，60/120 档 idx 后移2） |
| BC | idx105 fe40 `bc02` @0x85f30；idx594 fe00 `bc01` @0x87b95；idx700 fe4a `bc78` @0x87f4f | 仅 fe00 格随档：90档 bc02，其余 bc01；另两格四档同 |
| 8A | idx82 fed2 `8a34` @0x85e61；idx352 fe82 `8a42` @0x867df；idx595 fe00 `8a10` @0x87b9e；idx653 fe4a `8a02` @0x87da8 | 仅 fe00 格随档：60=8a15/90=8a13/120=8a11/144=8a10；另三格四档同 |
| CB | idx118 fe98 `cb01` @0x85fa5；idx286 fe82 `cb88` @0x8658d；idx592 fe98 `cb01` @0x87b83；idx715 fe4a `cbb0` @0x87fd6 | 仅 idx592 尾格随档：60档 cb02，其余 cb01；idx118 格四档恒 cb01 |
| 0200 | idx230 fe82 `0200` @0x86395；idx794 fe00 `0200` @0x88557（尾段 `fe00;0200`，其后 fea1 段） | 四档全同 |
| F1A3 | **init 内 0 次** | — |
| FBAA | **init 内 0 次** | — |

**FACT**：同名字节在不同页是不同寄存器空间（如 fe82 页 `8a42`/`cb88` 与 fe00 页分频 8a、fe98 页 cb 无关）；只按首字节匹配会误认。随帧率变的格只有三处：fe98 尾 cb、fe00 bc、fe00 8a，外加 60/120 档插入的 `fe44;497c3e`（idx593–594 位置，120档 file_off 约 0x7e3c4 段）。四档 difflib 全量差异（以 144 为基准）：60档 = cb01→cb02+插 fe44/497c3e、8a10→8a15；90档 = bc01/8a10→bc02/8a13；120档 = 插 fe44/497c3e、8a10→8a11。无其他差异。

**FACT**（init 外对照，防错位）：DVT3 timing-switch（144档属性 file_off=0x88658）= `fe98 cb01 fe00 bc01 8a10`；res-switch（144档属性 file_off=0x858f4，21条）= `fe98 cb01 fe00 bc01 fe44 7180 4d3f 7800 7900 fe00 8a10 0200 f1a3 fe44 7100 4d00 7809 79cf fe00 8a10 fbaa(w15)`，其中 0200 idx11 @0x85957、f1a3 idx12 @0x85960、fbaa idx20 @0x859a8 wait=15。**INFERENCE**：fbaa 的 wait 随档变（60/120档 w18、90档 w24、144档 w15，evidence §6）形态像延时/等待格，语义 UNKNOWN。

### A4. DVT1 vs DVT3（同五页/同寄存器）

**FACT**：

| 页 | DVT1 init（144档） | DVT3 init（144档） |
|---|---|---|
| FE82/FE5A/FE85 | **全部缺失**（0条） | 186/71/34 条（见 A2） |
| FE98 | 17条，哈希 fd23f093439003ed（120/144同；60档 4c629520c48573b5、90档 d40632fc993749db）：`fe98 c48a 020d 0338 c60d c737 cb01 ce08 fe98 2f00 fe98 0d40 fe98 3100 fe98 c60cd4 cb01`，idx112–201，file_off 0x772ff–0x7762a | 25条（见 A2），多出 idx497–505 段 `bd0c…cd25`，且首段 c6/c7/ce 值不同（c60c/c7d4/ce48 vs c60d/c737/ce08），尾段无 c6 三字节 |
| FE4A | 135条单段 idx204–338，哈希 8efffc1cf9b62d2c（四档同），file_off 0x7763c–0x77afb | 155条两段（14+141），第二段与 DVT1 单段同构但多处值不同（如 203f/2102… vs 203c/2102、6201/63fe vs 6202/63fe、872a/8800 vs 8702/88fe、a301/a4fe vs a302/a4fe、c600/c7b0 vs c601/c7ff、cbb0 vs cb98），尾部多 de03/df2b/e05f |
| C6 | fe98 `c60d` idx116、fe98 `c60cd4`（3B）idx200（90档 `c6113c`）、fe4a `c601` idx315 | fe98 `c60c`、fe82 `c602`、fe4a `c600`；无 c6 三字节（但 aod-on 内有 c60cd4，evidence §7） |
| BC | fe40 `bc02`、fe4a `bc78`；**fe00 页无 bc** | 多 fe00 `bc01/bc02` 随档格 |
| 8A | fed2 `8a34`、fe00 分频格、fe4a `8a02`；无 fe82 `8a42` | 多 fe82 `8a42`；分频值逐档相同 |
| CB | fe98 `cb01`×2（尾格 60档 cb02）、fe4a `cb98` | fe98 `cb01`×2（尾格同规则）、fe82 `cb88`、fe4a `cbb0` |
| 0200 | init 内 1 次：fe00 idx343 @0x77b1f；另 timing-switch 末尾 1 次（144档属性 file_off=0x77bb4，0200 idx10 @0x77c0f） | init 内 2 次（fe82+fe00）；timing-switch 内 0 次，res-switch 内 1 次 |
| F1A3/FBAA | init/timing-switch 内均 0 次；dvt1 无 res-switch 属性 | 仅 res-switch 内各 1 次 |

**FACT**：两变体主机时序/8a 分频/cb/49/ASIC/higher 逐档相同（evidence §2/§3/§5）；差异集中在 init 规模（358 vs 821 条）、FE82/FE5A/FE85 整页、FE98 尾段 c6↔bc、FE4A 前置四格（dvt1 timing-switch 独有 `fe4a;6202;8702;a302;c902`，dvt3 切档路径从不写）。
**INFERENCE**（沿用 evidence §10）：dvt3 是同一面板后期标定版而非不同 DDIC；dvt1 序列不能直接当 dvt3 解锁配方。fe4a 前置四格与 c6 是 dvt3 切档路径未写过的已知值格，属未排除差异轴，但语义 UNKNOWN，本轮不建议据此写硬件。

### A5. 公开资料寄存器语义（不猜）

- **FACT**：本轮检索（RM69390 datasheet / "rm69390" kernel / "RM69390" Raydium）无 RM69390 数据手册、寄存器表、开源驱动命中；命中均为异型号：RM69090（480×480，2019）、RM69330（480×480，2017）、RM69092、RM690C0（480×600）数据手册，及 RM69380 内核补丁（EDO 面板）。**RM69380 ≠ RM69390**，其页/寄存器定义不得套用。
- **INFERENCE（仅家族形态）**：异型号 Raydium 开源驱动（RM68200/RM67162/RM690B0）一致以 `0xFE` 为 manufacturer command set 页选（CMD mode switch），`fe00` 回用户命令集——与本机序列结构吻合，支持「fe XX = 页选」这一层判读；但各页号（82/5a/85/98/4a）与页内寄存器在异型号间无对应表，语义仍 UNKNOWN。
- **FACT（本机实测既有记录）**：cb 改 00 屏幕变绿（色彩相关，永不再碰）；8a fe00 格 0x0f 单改锁 90；bc 单改/组合阴性。语义定性到此为止，不外推。

---

## B. RM69390 OSC/PLL/OTP 独立调查

### B1. 已证实（本机材料，FACT）

1. 配置层无 150 表示：DT timing/命令集/TE 表（`vivo,panel-fps-te-high-time-table`=(60,9000)(90,800)(120,800)(144,800)，根属性 file_off=0x7bdd4）、VIS 枚举、NT72325 usecase 三层封顶 144（006/007/004/005）。
2. `panel_set_osc`/`vis_dsi_set_panel_osc` 是布尔开关（w0&1），无频率参数；调用点全传 0。`osc_trim` 只有字符串面，DT 无 osc 属性、无 osc_trim 命令集（006 §4）。**没有外推 OSC 寄存器值的软件入口。**
3. init 五大页四档共用、无随档字段（§A2）；帧周期相关已知组（8a/fe44 71·4x/ASIC 52ff/higher 75/bc）单变量+全组合外推注入真发出仍锁 144，整条 res-switch 120 能把扫描拉到 120（向下控扫描成立，向上封顶未证）（006 §5）。
4. higher_fps 是 61/122Hz 微升档开关（fe40 页 75f2/75fb），不是 144→150 档位（006 §4）。

### B2. 他型号推断（明确标注，不可搬值）

- **异型号先例（方向参考）**：RM692H5（红魔，1216×2688）社区 DTBO 称改内部 OSC 页（其称 DCS page 0xD4 一组值）可 144→165 真扫描；另一社区仓库则称 RM692H5 硬件上限约 144.2Hz、165 只是软件 pacing、刷新档位烧在 DDIC MTP bank。**两说法互相矛盾**，且均为异型号异面板，寄存器页/值/结论一律不可搬到 RM69390；仅说明「DDIC 内部 OSC/MTP 可能参与封顶」这一方向在同厂商其他型号被提出过。
- **异型号形态**：RM69090/RM69330 手册称内置 RC oscillator、gamma 分 RGB 调节——只说明该家族 DDIC 普遍有内部振荡与标定表，不证明 RM69390 的 OSC 结构/可编程性。
- 京东方 Q10+ 170Hz 等为异面板 LTPS 方案（006 §7），不可类比本机 LTPO command mode。

### B3. 未知（UNKNOWN / NOT TESTED）

- **UNKNOWN**：RM69390 是否有可编程 OSC/PLL 分频寄存器、位于哪一页、OTP/MTP 熔丝是否锁死档位、init 五页中是否含 OSC 静态标定格。无手册、无寄存器图，静态材料无法证实也无法证伪。
- **UNKNOWN**：面板/DDIC 物理上限（144 是配置上限还是物理上限，未分离）。
- **NOT TESTED**：DDIC 寄存器读回、TE 引脚实测、光学测量、NT72325 运行时 TX 状态（沿用 006/007）。

**B 结论**：OSC/PLL/OTP 线现有证据只支持「配置层无入口、物理层未知」；任何具体 OSC 页/值说法目前都只能是异型号推断，不得作为本机写入依据。

---

## E. BOE 面板物理规格（web 检索）

**FACT（机型对应）**：V2408A / pd2408 = iQOO 13（vivo 官方参数页列 V2408A；公开设备库列 codename PD2408）。本机 DT 面板名 `pd2408_boe_rm69390_144hz_wqhd_plus_dsc_cmd_dvt3` 与之对应；DDIC 名 `rm69390`、物理尺寸属性 72×158（mm，根属性 file_off=0x7bee8/0x7bed8，与 6.82" 19.8:9 有效区量级吻合，INFERENCE）。

**FACT（公开规格，多源一致）**：

| 项 | 公开规格 |
|---|---|
| 面板 | BOE 独供、Q10 发光材料（首发）、8T LTPO 柔性直屏、圆偏振光 |
| 尺寸/分辨率 | 6.82 英寸、3168×1440（2K）、510 ppi、19.8:9 |
| 刷新率 | 1–144Hz 自适应（官方最高 144Hz） |
| 亮度 | 典型 800nit / 全局峰值（HBM）1800nit / 局部峰值 4500nit |
| 调光 | 2592Hz 全亮度高频 PWM + 类 DC（1pulse） |
| 色彩 | 10.7 亿色、P3 色域、对比度 8000000:1、HDR10+ |
| 厂商宣称 | Q10 相对前代全局峰值 +12.5%、功耗 −10%、寿命 +33%、拖影 −15%、偏色改善 50%+（厂商口径，非独立实测） |

来源：vivo 官方参数页 https://www.vivo.com.cn/vivo/param/iqoo13 ；BOE 供屏报道 https://www.itavcn.cn/news/202411/20241101/77598.shtml ；IT之家发布报道 https://www.ithome.com/0/806/472.htm ；快科技发布/评测 https://news.mydrivers.com/1/1011/1011131.htm 、https://news.mydrivers.com/1/1012/1012470_all.htm 。

**UNKNOWN**：BOE 面板模组型号、DDIC 封装/批次、面板厂规格书中的最大帧率/行频/GOA 时序余量——公开渠道无模组级规格书；整机规格只背书到 144Hz。Q10+（真我 GT8 Pro 3136×1440、iQOO Neo11 等）是后续异面板，不可把其规格/上限套到本机 Q10。
**INFERENCE**：公开物理规格与本机 DT（1440×3168、DSC cmd mode、60/90/120/144 四档、TE 表封顶 144）完全一致，无公开证据支持该面板存在 150Hz 物理档位；但整机规格封顶 ≠ 物理封顶证明，物理上限仍 UNKNOWN。

---

## 证据等级汇总

| 结论 | 等级 | 依据 |
|---|---|---|
| 五页四档逐字节相同（FE98 仅 60档尾 cb 差） | FACT | entry24.dtb 逐页哈希 §A2，file_off 见表 |
| C6/BC/8A/CB 多页多格、随档格仅三处 | FACT | §A3 全出现表 |
| F1A3/FBAA 不在 init、只在 res-switch | FACT | §A3，res-switch file_off=0x858f4 |
| FE82/FE5A/FE85 为 dvt3 独有、dvt1 缺失 | FACT | §A4 |
| 五页/各寄存器语义 | UNKNOWN | 无 RM69390 手册，异型号不套用 |
| fe XX 为页选（家族形态） | INFERENCE | 异型号开源驱动 + 本机序列结构 |
| OSC 布尔开关、无频率入口 | FACT | 006 §4 反汇编 |
| RM69390 OSC/PLL/OTP 寄存器图与熔丝 | UNKNOWN | 无公开材料 |
| RM692H5 OSC/MTP 说法 | 他型号推断（且互相矛盾） | 社区仓库，不可搬 |
| BOE Q10 整机规格封顶 144Hz | FACT（公开规格） | vivo 官方页等多源 |
| 面板物理上限 | UNKNOWN | 无模组规格书 |
| TE/光学/寄存器读回 | NOT TESTED | 无样本 |

## 下一步最小只读步（建议，不执行写入）

1. lcm_fps 三档对照 + dmesg 查 NT72325 匹配中止行（003/006 已备）。
2. 若要继续 A 线：对 FE82/FE5A/FE85 做地址段结构统计（地址连续性/重复组）纯静态归类，仍不猜语义；或查 dvt2/1p3h/base 变体同页有无，判断五页是批次标定还是功能页。
3. B 线无新只读入口，除非拿到 RM69390 手册或寄存器读回路径验证。
# Task008-C NT72325 状态读回（只读静态研究）

日期 2026-12-30。材料：`ANALYSIS.md`、`research-repo/MUSE_REPORT_002/003/004/005.md`（已读），
本轮用 llvm-objdump-23 -dr 新反汇编 `vivo_display.ko`(1376888B)/`msm_drm.ko`(5584904B) 与
`workspace/user/files/vendor.novatek.hardware.visdisplaysrv_1.0-impl_3_as4k.so`(313088B) 复核并扩展。
只读，未调用 DS，未触设备。偏移均为 vivo_display.ko `.text` 偏移（so 注明）。

## 结论先行

- FACT：真读回面齐全且分工明确——任意寄存器 `handleReadRegister`、ASIC 设置字 `getAsicSetting`
  (0x9f0a0128)、FRC 阶段 `GetFrcStatus/isFRCStatusReady` (0x9f0a000c)、异常 `getAbnormalStatus`
  (API cmd 0x8fa2ffff→0x9f0a0128 邻域)、USECASE_INFO 轮询字 0x9f0a00d0/0xd4。
  但**没有任何一个读回面含 TX 帧率/扫描率字段**：enTx0Framerate 是保存值，enScenario 只给
  scenario，USECASE_INFO 只给 0x5a21/0x5a32 就绪魔数。150 是否真扫描仍只能靠 lcm_fps/TE 类证据。
- FACT：150 FPS-match 只在 scenario 转换 0→1/5→1/0→5/1→5 且三跳过条件全不成立时执行；
  保存值 150 时必失败整单中止 0xdeadfffc。`setIoctlUseCase` 全模块仅 2 个调用点，
  其一传字面量 1004 作指针、copy_from_user 必失败，是死路径（本轮新发现，修正 003「唯一路径」表述）。
- FACT：隐藏 150 表不存在（本轮三文件全扫）：so 无 #150 立即数，vivo/msm 的 #0x96 全是
  printk 行号/超时/EDID 等无关值；TX 枚举封顶 5=144、MAX=12 哨兵（004 已闭合）。

## 1. 读回函数逐个（FACT，除注明）

### getDeviceRegister@0x49078（0x1f8B，89 调用点）
`getDeviceRegister(u32 reg, u32 *out) -> 1 成功 / 0 失败`。锁 `spidev+0x90` mutex；
`genVisSpiHandshakingFlow` 决定是否先 `setDeviceReady/setDeviceReadyIC(1)` 握手；
SPI 两段：先发 8B 地址帧，再发 0x44 头 8B 读回，`spiDataTranfer@0x47a70` 执行，结果写 *out。
注意：读操作带握手副作用（可能拉 ready 线），不是纯被动读；并发靠同一 mutex 串行。
`fake_getDeviceRegister@0x493ec`：只发 4B 0x43 帧不读数据，返回 1/0——假读，勿用。
`getDeviceRegisterWithLength@0x49274`：批量版，`getDataLog@0x36a0c` 用它整段 dump；
`vis_display_regRead@0x36b98`（唯一调用方 vis_display_log_print@0x36eac）是日志转储面，非 ioctl。

### handleReadRegister@0x40648（ioctl 块 NVT_IOC_RD_REGISTER，ioctl_vis_display@0x39778 内 0x3ae2c 日志/0x3ae5c 调用）
copy_from_user 8B {addr,value} → `getDeviceRegister(addr,&value)` → copy_to_user 8B。
失败码：copy_from 失败 0xdeadffff，SPI 读失败 0xdeadfffd，copy_to 失败 0xdeadffff。
任意 NT72325 寄存器可读，是读 d0/d4/0128 的通用面。运行时是否被 HAL/权限放行：NOT TESTED。

### getAsicSetting@0x3f6a4（ioctl 块 NVT_IOC_WR_ASIC，0x3b084 日志/0x3b0b4 调用；名 WR 实为读）
门控：`gpstVisDriverStatus[0]==2` 才真读，否则输出全零结构仍 copy_to_user 60B 返回 0。
真读序：`writeAPICmd(0x8f200000)`（失败返 0xdeadfff7）→ `getDeviceRegister(0x9f0a0128)`。
0128 全模块仅此一处构造（mov #0x128+movk 0x9f0a @0x3f710），无第二读者。
位定义（ubfx @0x3f74c–0x3f784 逐条复核，与 002 一致）见 §2。
混杂项：输出结构 enMEMC=`[.bss+0x1f08+0x18]`、enTx0Framerate=`[.bss+0x1f08]`，
均为保存的请求副本，非读回；其余字段来自 0128。copy_to_user 60B @0x3f8ac。

### GetFrcStatus@0x3ee84（ioctl 块 NVT_IOC_WR_FRC_STATUS，0x3adec/0x3ae1c）/ isFRCStatusReady@0x37108
两者都读 **0x9f0a000c**（mov #0xc+movk 0x9f0a @0x3ef58/0x3716c），不是 d0。
魔数判读：0x72316666 / 0x72317777 / 0x72318888 三档（IC 阶段字，语义 UNKNOWN，仅知区分）。
- GetFrcStatus：`gpstVisDriverStatus` 为 NULL 返 0xdeadfffe；状态字 [0]∈{1,5}→预置码 5 后读，
  =2→直接读，其他→码 4 不读。读后映射 6666→2、7777→1、8888→0、其他→6；
  copy_to_user 8B {码, 状态=1 时 vis_dsi_isMipiBusReady()&1 否则 0}。
- isFRCStatusReady：状态∈{1,2} 才读 000c，6666/7777→返 1，否则 0。唯一调用方
  vis_display_log_dump@0x372d8（日志面，非 ioctl）。8888 在此判未就绪、GetFrcStatus 映射 0，
  两处口径一致（INFERENCE：8888=未就绪/异常阶段，6666/7777=两种就绪）。

### getAbnormalStatus@0x3fd58（ioctl 块 NVT_IOC_RD_ABNORMAL_GPIO，0x3aa64/0x3aa94）
`readAPICmd(0x8fa2ffff,&val)` → copy_to_user 4B；失败 0xdeadfff7。
readAPICmd@0x49b6c 本体：轮询 0x9f0a0120 期望全 1（mask -1）→轮询 0x9f0a0124 bit0=1→
`setDeviceRegister(0x9f0a0120, cmd)` 写命令→再轮询 0120/0124→`getDeviceRegister(0x9f0a0128,&out)`。
即异常状态最终也落在 0128 读回，但经 API 命令通道、带写寄存器副作用，不是纯读。
val 位语义 UNKNOWN（驱动只整字回传+日志 `Get Abnormal Status : u32RegValue[0x%08x]`）。
附：getPanelESDStatus@0x40258（WR_ESD 块 0x3a7c0/0x3a7f0）读 0x9f0a01c4 取 >>24 回传 4B，
失败 0xdeadfffe——ESD 面，与帧率无关。

## 2. 状态寄存器 0x9f0a0128 位定义（FACT，getAsicSetting ubfx）

| 位 | 字段 | 位 | 字段 |
|---|---|---|---|
| 0 | enMemcType | 11–14 | **enScenario（IC 实际 scenario 读回）** |
| 1–3 | enMEMCInterpolation | 16/17/18/19 | bColorEn/bColorLiteEn/bUIWhiteBalanceEn/bMixerWhiteBalanceEn |
| 4–6 | enNR | 20–21 | enSharpness |
| 8–9 | enAISR | 22–23 | enCCE |
| 10 | enCSITx | 24–25 enSDR2HDR，26–27 enLUT3D，28–29 enPCC | |

位 7、15、30、31 未提取，语义 UNKNOWN。**无帧率位**：0128 读回只能证 scenario/PQ 开关，
证不了 TX=144 还是 150。enScenario 读回与 gstUsecaseCmd 保存值对照可判「表是否真下发」
（保存 DISPLAY1 而读回 STANDBY ⇒ 下发没生效），这是它对 150 问题的唯一判别力（INFERENCE）。

## 3. USECASE_INFO 0x9f0a00d0 / 0xd4（FACT，本轮补全构造方式）

两字均由基址 0x9f0a000c 加偏移构造（+0xc4=d0、+0xc8=d4），故早期按 mov #0xd0 搜会漏
setIoctlUseCase 内的轮询点。轮询器 `pollingRegister@0x49584(reg,expect,mask,timeout)`：
循环 getDeviceRegister，`(val & mask)==expect` 成功返 0，超时返 0xdeadfff7，间隔 usleep 3–3.1ms。
setIoctlUseCase 内三处（提交尾段）：
- d0 期望 0x5a000000 mask 0xffff0000 超时 10000 @0x3d938，前置 sendDeviceCommand(15,0xf7,0)，
  门控 status+0x224（Pre-Init 就绪检查）；
- **d4 期望 0x5a320000** mask 0xffff0000 超时 5000 @0x3db48，前置 sendDeviceCommand(15,0xf9,
  status+0x21c)（PQ 表通知完成，字符串 USECASE_IFNO_DSW）；
- **d0 期望 0x5a210000** mask 0xffff0000 超时 5000 @0x3dbc0，门控 status+0x20c
  （usecase apply 就绪，USECASE_IFNO_SYS；超时且 scenario∉{0,4} 走 0x3e068 失败路，
  scenario∈{0,4} 只警告 do nothing）。
d0 其他读者：vis_dsi_isMipiBusReady@0x320e4（直读判 0x5a00xxxx）、sendDeviceBurstCommand
@0x4a094/0x4a0c8（期望 0x5a010000）、vis_ops_setTrigger@0x40afc/0x40b50、工厂模式多处
（polling 期望 0x5a210000 mask 0xff3f0000）。d4 除 setIoctlUseCase @0x3db48 外无其他构造点。
语义：高 16 位魔数 0x5a21/0x5a32/0x5a01/0x5a00 是就绪签名，低 16 位被 mask 掉、驱动不判读，
位语义 UNKNOWN。读回 d0/d4 只能证 IC 处于「已应用 usecase」态，证不了哪张表/什么帧率。

## 4. 150 FPS-match 调用条件（FACT，复核 003/005）

保存值：dsi_panel_switch→nvtchip_fps_notify@0x5698→vis_fps_notify@0x32aa4 原样存
gpstVisDsiStatus[0]，150 存 150 不钳制。匹配器 vis_dsi_isPanelFpsMatch@0x31648：
枚举 2↔60/3↔90/4↔120/5↔144（cmp @0x316dc–0x31714），保存值 0 或 360(0x168) 放行，
NULL status 返 0，其余（含保存 150×任何枚举、枚举 0/1/6–11）返 0。
唯一调用点 setIoctlUseCase@0x3c49c，参数 enFrameRateTx0（请求 struct+0x5c→[sp+0x14c]）。
执行前置（@0x3c470 起，任一成立跳过直达 prepare 0x3c4a4）：
1. gbEnableSkipFpsCheck!=0（唯一写者工厂 step_test@0x4b3dc，默认 0）；
2. gu8TESource(.bss+0x2004) bit0=1（写者 ioctl 工厂块 @0x3b274，默认 0）；
3. gpstVisDriverStatus+0x204==0。+0x204 每单先清（@0x3c064 起清块），仅转换
   0→5(@0x3c100)/0→1(@0x3c12c)/5→1(@0x3c14c)/1→5(@0x3c168) 置 1，全模块仅此四写。
失败路 @0x3c714：日志 TX0 FPS does not match（debug_level>5 才打，默认 3 不打），
返 0xdeadfffc，prepare/SPI 提交/gstUsecaseCmd 写回全不执行。
即保存 150 时：DISPLAY1/2 切入单必拒（若 HAL 真提交）；同 scenario 重提交跳过检查、
按场景枚举（最高 5=144）下发 144 表。两路 IC 都停 144 表。真机是否触发过：NOT TESTED。

## 5. setIoctlUseCase@0x3bcd0 全部调用路径与跳过条件（FACT）

全模块仅 2 调用点（.text+0x3bcd0 重定位全扫），msm_drm/so 无直调（so 经 ioctl）：
- **主路径** ioctl_vis_display@0x3b53c：WR_USECASE（0x41306e01，so 三处下发
  0x2866c/0x29e00/0x3b350，004），x0=用户指针，返回值即 ioctl 返回，尾日志
  NVT_IOC_WR_USECASE END。compat_ioctl_vis_display@0x3b6e0 转发同一分发。
- **死路径（新）** ioctl_vis_display@0x3b30c：x0=字面量 1004。函数入口无条件
  copy_from_user(sp+0x160, x0, 304) @0x3bd24，1004 必失败→@0x3c0b8 返 0xdeadfffe，
  永远到不了 FPS 检查/prepare。对应哪个 ioctl 号 UNKNOWN（分发二叉树未逐叶解码），
  但与 150 无关，可排除。
函数内跳过/早退全表：copy_from 失败→0xdeadfffe；spidev==NULL→日志 There is no spi data
返 0（@0x3c408，不查 FPS 不下发）；三跳过条件（§4）→跳过 FPS 检查照常 prepare 下发；
FPS 不匹配→0xdeadfffc 整单中止。prepare 内帧率二分 enFrameRateTx0==5/!=5（005），
无 150 支；提交尾 d0/d4 轮询超时按 scenario 分流（§3）。
HAL 侧：setUsecaseByScene@0x3ad78（so）只打包 scene/camera/zoom ID 下发，
enFrameRateTx0 来自 ASICScene.xml 场景表（设备端最高 5=144，004），150 请求不是其输入。

## 6. 隐藏 150 表排查（FACT：无）

- so：cmp/mov #0x96 零处；tx_fr_debug@0x44418 仅 0/1/2/3/4/5/12，6–11 空号，纯日志查名。
- vivo_display.ko：#0x96 共 16 处——panel_switch_ltpo_min_fps/panel_set_sre/panel_switch_dmr
  的 printk 行号、工厂模式 polling 超时/行号、sendIsoMetadataInfo 行号，无一帧率比较/表项。
- msm_drm.ko：#0x96 共 6 处——dp_debug/encoder_rc/EDID 解析/dsi_panel_unlock 行号与超时。
- 字符串：三文件无 FPS=150/150Hz/EN_USECASE_TX_FR_150；prepare 日志只有 FPS=144 与
  FPS 60/90/120 两类（005）。1590M datarate 支是 1440x3200 的 144 配置，勿误读。
结论：配置层（枚举/XML/prepare 二分/DT 命令集）封顶 144 已闭合，无隐藏 150 表可启用；
TX=6 是保留空号，改配置试 6 属写操作且语义 UNKNOWN，不做。

## 7. 证据分级与未决

| 项 | 级别 |
|---|---|
| 五读回面寄存器/魔数/位定义/失败码 | FACT（本轮反汇编逐条） |
| 0128/d0/d4 无帧率字段，证不了 150 扫描 | FACT |
| enScenario 读回 vs 保存值可判下发是否生效 | INFERENCE |
| 150 保存值下切入单必拒/重提交下发 144 表 | FACT（路径）；真机触发 NOT TESTED |
| setIoctlUseCase 第二调用点为死路径 | FACT（x0=1004）；对应 ioctl 号 UNKNOWN |
| 隐藏 150 表 | FACT 不存在（三文件全扫） |
| 000c 三魔数、0128 位 7/15/30/31、d0/d4 低 16 位、异常字位语义 | UNKNOWN |
| HAL scenario 序列、skip 标志运行时值、RD_REGISTER 权限 | NOT TESTED |

最小下一步只读步（需 ener 手动，本轮未执行）：lcm_fps 120/144/请求150 三档对照
（判据见 003）+ 同期 logcat HAL usecase 行；若要读 IC 态，优先 RD_REGISTER 读
0x9f0a0128（enScenario）与 0x9f0a00d0/d4 对照 144 基线——注意 getDeviceRegister 带
握手副作用、getAbnormalStatus 带写命令副作用，执行前需单独审查，不在本轮授权内。
# Task008-D — PHY / PLL / DSI 时钟只读静态研究

日期 2026-12-30。只读：`msm_drm.ko`（llvm-objdump-23 -dr）、dtbo-entry24/25/26、ANALYSIS.md、MUSE_REPORT_002/005/006。未调用 DS，未写设备。偏移均为 msm_drm.ko .text 偏移（另注 dtbo）。

标注：FACT 直接证据 / INFERENCE 推导 / UNKNOWN 无证据 / NOT TESTED 未验证。

## 结论摘要

- **FACT（修正 002 的 UNKNOWN）**：本机 PHY 是 **v7.2**、PLL 是 **3nm**：dtbo fragment@84 overlay 节点 `qcom,mdss_dsi_phy0@ae95500` / `phy1@ae97500`，compatible=`qcom,dsi-phy-v7.2`，pll-label=`dsi_pll_3nm`，`qcom,dsi-pll-ssc-mode=down-spread`（三 entry 一致）。故相关 hw 函数是 `dsi_phy_hw_*_v7_2` + `dsi_pll_3nm_*`，v3/v4/v5 分支与本机无关。
- **FACT**：四目标函数分工明确，且**只有 set_timing_params 在 command-mode 切档路径上**；config_dynamic_refresh 与 update_phy_timings 只出现在 video-mode 动态时钟路径（+ mgr phy enable），本机 cmd mode 切 150 时根本不走——即切档时驱动**从不按新时钟重算 PHY timing**，只把 DT 数组原样缓存/提交。
- **FACT**：`dsi_clk_set_link_frequencies` **不编程任何硬件**，只把 byte/byte_intf/pixel/esc 四个频率存进 clk-manager entry；真正 `clk_set_rate` 在 link HS clock start 时发生，而 byte/pixel clock 的 clk ops `set_rate` 是 **stub（mov w0,#0; ret）**——频率实际由 PLL configure/toggle 在 PHY enable 时编程，clk 框架层只是记账。host_cfg 回读 1595833333 只证明记账值，不证明 PLL 已锁到对应 VCO。
- **FACT**：PLL 锁定有硬件轮询：`dsi_pll_3nm_toggle@0x14f918` 轮询 PLL 状态寄存器 bit0，超时返回 -110 并打 `DSI_PLL_%d: lock failed, status=0x%08x`。存量日志无此行（002 已查日志面；本轮未重查设备日志，标 NOT TESTED 于 150 档）。
- **INFERENCE**：144 配置复用到 150 时，PHY timing 计数不变、UI 缩短 4.0%，绝对时长同缩 4.0%；link 余量比例与 144 相同（002 §4）。PHY/PLL 层没有发现 144 硬封顶（validate_mode 无频率检查、set_link 无上限钳制、timing_val 只查长度）。锁帧更像在配置表示层（005/006），PHY 计数 -4% 不像能造成干净的 144.9 锁定；但面板侧接收裕量与 PLL 实际锁定频率均 NOT TESTED，不能排除。

## 1. dsi_phy_set_timing_params @0x13dac0（264B）

FACT：
- 签名 (phy, u32 *timing_array, len, commit_bool)。任一为空/len=0 返回 -22 并打日志（0x13db80）。
- 持 phy+0x20 mutex；调 ops 表 phy+0xc8（timing_val，kCFI 0x11389b63）写 phy+0x218 timing_params；成功置 phy+0x260 cached=1（0x13db38-40）。
- commit 且 ops phy+0xf8（commit_phy_timing，kCFI 0x3dd9e28b）非空时，才以 (phy+0x58, phy+0x218) 调 commit 写寄存器（0x13db44-70）；commit=0 只缓存不写硬件。
- 调用点全表（6 处）：`dsi_display_set_mode` 0x169b2c/0x169b70（动态刷新路径，commit=w27）、0x169de0/0x169e24（普通路径，commit=0）；`dsi_display_pre_kickoff` 0x16b024/0x16b06c（commit=mode flags bit3，0x16b020 ubfx #3）。参数恒为 priv+0x14d0 数组指针 / priv+0x14d8 长度，phy 取 display+0xc8（主）/ +0xf8（副，display+0xa8>=2 时）。
- 即：**切档时只缓存 DT 144 数组，寄存器提交推迟到 pre_kickoff（flags bit3）或 phy_enable**。150 克隆共用 144 priv ⇒ 数组、长度与 144 逐字节相同（006 §2）。

## 2. dsi_phy_config_dynamic_refresh @0x13dc80（180B）

FACT：
- (phy, dyn_refresh_cfg*, bool)：持 mutex，调 ops phy+0x140（dyn_refresh_config，kCFI 0x97fe8cc0，参数 phy+0x58, phy+0x188, bool&1）与 phy+0x148（dyn_refresh_pipe_delay，kCFI 0xe1d94fd8）。无返回值、无频率参数。
- v7_2 实现 `dsi_phy_hw_v7_2_dyn_refresh_config@0x145398` 把 cfg+0xc4.. 的字节打包写 PHY 寄存器 base+0x60 起（动态刷新影子寄存器组），与 timing commit 的 base+0xb4..0xe8 是两组。
- 调用点仅 2 处，均在 `dsi_display_dynamic_clk_switch_vid`（0x16f9e0/0x16fa08，video mode 动态改时钟）。**cmd mode 本机切档不调用**；set_mode 里只见 `dsi_phy_dynamic_refresh_trigger_sel`（0x1698e8，flags 路径），不是 config。

## 3. dsi_phy_update_phy_timings @0x13d61c（236B）

FACT：
- (phy, host_cfg, bool)：memcpy host_cfg+0x90 起 192B 到 phy+0x2f8；调 ops phy+0xc0（calculate_timing_params，kCFI 0xb7932015）以 (phy+0x58, phy+0x2f8, host_cfg+4, phy+0x218, bool&1) **按 host_cfg 里的 bit_clk 现算 timing**；成功置 phy+0x260=1。
- 计算本体 `dsi_phy_hw_calculate_timing_params@0x145dd4`（3844B）：取 bit_clk（flag 时 host+0x30，否则由 porch/refresh/bpp 现算，0x145e80-0x145f24），换算 Mbps ceil（(rate+999999)/1000000，0x145f28-48），再用栈上 ns 量级规格常数（如 38/95、192/10、1000/20 等成对 min/max，0x145f4c-88）逐项算 clk_prepare/clk_zero/hs_prepare/hs_zero/ta_* 的计数值并钳制、打 mipi_min/max 与 rec_min/max 日志。**即计数是 UI 计量（时长 ns × 速率），DT 数组是预先算好的同类计数**（INFERENCE：逐 index 名称对应未逐项解码，UNKNOWN）。
- 调用点 4 处：dynamic_clk_switch_vid 0x16f6b0/0x16f6cc（bool=1）、`dsi_display_mgr_phy_control_enable` 0x1711b4/0x1711d8（bool=0，phy enable 前）。**普通 cmd 切档（set_mode/pre_kickoff）不调用** ⇒ 150 时计数不会按 1595.8Mbps 重算，仍是 DT 144 值。这与 002 §4 一致，本轮补全调用点全表。
- `dsi_phy_enable@0x13d43c`：phy+0x260 cached=1 时跳过 calculate，直接 commit（ops+0x90）+ enable（ops+0xa0）；未缓存才走 calculate（0x13d574 起）。set_mode 已缓存 ⇒ enable 用 DT 值。

## 4. dsi_clk_set_link_frequencies @0x1803d4（168B）与时钟编程链

FACT：
- 签名 (clk_handle, packed_byte/byte_intf, packed_pixel/esc, ctrl_idx)。按 [handle_priv+0x60]=count、[priv+0x158/+0x15c]=ctrl id 匹配 entry（48B/项），`stp x1,x2,[entry+0xe8]` 存四频率（+0xe8 byte、+0xec byte_intf、+0xf0 pixel、+0xf4 esc，相对 priv 基址；entry 基址=priv+0xc8+idx*48，频率在 entry+0x20..0x2c）。不匹配返回 -22。**无 clk_set_rate、无寄存器写。**
- 调用点 2 处：`dsi_ctrl_update_host_config@0x155ba8` 0x155fd4（参数 ctrl+0x590 打包值、ctrl idx=[ctrl+8]）与 `dsi_display_update_dsi_bitrate` 0x170178。
- ctrl_update_host_config 两路（修正/细化 002）：flags&0x31!=0 ⇒ 只 memcpy host_cfg 344B 到 ctrl+0x5d0（0x155c40）后返回，**不更新 link 频率**；flags&0x31==0 ⇒ 计算 lanes/bpp/bit_clk_total/pclk/byte_clk（0x155d3c 起；host+0x88 非 0 时 bit_clk_total=host+0x88×lanes，byte=bit/8 取整到偶数，pclk=bit_total/bpp，host+0x38=1 时 CPHY 式 ×7/8 修正），缓存 ctrl+0x590..0x59c，调 set_link_frequencies 存值，再 memcpy（0x15601c→0x155c40）。host+0x88==0 的现算回落 capped by priv+0x1508（0x155dec 起），150 patch 后非 0 不走。
- 真正 apply：`dsi_clk_req_state@0x180b1c` → `dsi_recheck_clk_state@0x180ed4` → `dsi_clk_update_link_clk_state@0x1820dc` → `dsi_link_hs_clk_start@0x182804`：对 entry 的 byte/pixel/byte_intf clk 依次 clk_set_rate(entry+0x20/+0x28/+0x24 存储值) + prepare/enable（0x1828f0-0x182a04）。两个跳过条件：priv+0x1a0 / +0x1a1 标志置位（trusted-VM/bypass 类，0x182848-58）时只 prepare/enable 不 set_rate。
- **关键**：byte/pixel clk 的 provider ops set_rate 是 stub。3nm byteclk ops 表 .rodata+0x81a98：prepare=0x14b0b8 stub、unprepare=0x14b0d4 stub、recalc=0x14b828、round=0x14b974、set_rate=stub（0x14b37c/0x14b388/0x14b394 三个 stub 均为 mov w0,#0;ret）。即 clk_set_rate(byte,199.48MHz) 在 clk 框架层**什么都不做、恒成功**；实际 VCO/分频由 `dsi_pll_3nm_configure@0x14e154` + `dsi_pll_3nm_toggle@0x14f918` 在 PHY configure/enable 时按 phy/pll 结构体字段（bpp→pll+0xa0、lanes→pll+0xa4、phy+0x2bc→pll+0xac，见 dsi_phy_configure@0x13cf4c）编程。
- recalc 是真读硬件：`dsi_pll_byteclk_recalc_rate`（3nm 版 0x14b828）读分频寄存器（base+0x10 &0xf）与 VCO dec/frac 反算。⇒ `clk_get_rate(byte_clk)` / clk summary 是 PLL 实际频率的只读证据面（NOT TESTED 于 150）。
- `dsi_clk_set_byte_clk_rate@0x1805cc` / `set_pixel_clk_rate@0x18052c`（真 clk_set_rate+回存）调用点仅 dynamic_clk_switch_vid（各 4 处），cmd 切档不走；且其 clk_set_rate 同样落到 stub。
- `dsi_phy_set_clk_freq@0x13da34` 只置 phy+0x3d0=1 并打日志（byte_clk<<3），调用点仅 display_bind 两处，不是切档编程入口。
- `dsi_phy_validate_mode@0x13cd48` 只查空指针，无频率/refresh 上限检查。set_link、timing_val 均无 144 钳制。

## 5. PHY 版本与 timing 单位

FACT：
- 版本 v7.2（dtbo compatible，见摘要）；ops 表 dsi_phy_v7_2 .rodata+0x814d4。`dsi_phy_get_version@0x13c928` 返回 [phy+0x50] 首字段，无调用点（死代码/导出备用）。
- timing_val v7_2 @0x1452d8：len 必须=14，否则 -22；u32 数组逐项截断为 u8 存 timing_params+0x34..0x41。v4/v5 同为 14、偏移相同；v3 为 12、偏移 +0x28 起——本机 14 长与 v7.2 吻合，长度不符会直接报错而非静默降级。
- commit v7_2 @0x14452c：timing_params+0x34..0x41 共 14 字节依次 writel 到 PHY base+0xb4,0xb8,…,0xe8（步长 4），**无读回校验**。
- 单位：DT 数组 144 档 [0,53,13,13,31,28,13,13,12,2,4,0,42,18]、120 档 [0,40,10,11,27,26,10,11,10,2,4,0,33,15]（002 §4）。calculate 路径证明计数由 ns 规格×Mbps 导出 ⇒ UI 计量（INFERENCE，证据强度高）；逐 index 语义（clk_prepare/zero/pre/post/trail、hs_prepare/zero/trail/rqst/exit、ta_go/sure/get）与 idx0/idx11=0 的含义 UNKNOWN，未逐项解码 calculate 的栈表顺序。
- 150 外推计数（×150/144 取整，INFERENCE）：约 [0,55,14,14,32,29,14,14,13,2,4,0,44,19]。实际下发仍是 144 值。

## 6. 144 配置复用到 150 的限制（数值）

FACT/计算：
- lane rate 1532→1595.833 Mbps（+4.167%），UI 0.653→0.627ns，byte_clk 191.5→199.479MHz，pclk（30bpp 名义）204.27→212.78MHz，esc 19.2MHz 不变。
- PHY 计数不变 ⇒ 每项绝对时长 ×144/150 = -4.0%（如 idx1 53UI：34.6→33.2ns）。
- DSC 载荷占空比 85.8% 两档相同、link 余量 +7.31% 两档相同（002 §4 复核无误）。
- SSC down-spread 开启（dtbo），扩频深度 UNKNOWN；平均速率略低于标称，两档同比例，不构成 150 专属锁因（INFERENCE）。
- 驱动层无 150 专属拒绝：validate/set_link/timing_val/host_config 均不查 144 上限；host_cfg+0x88 patch 后回读 1595833333 已实测（v14，ANALYSIS.md）。但因 set_rate stub，**该回读不证明 PLL VCO 已变**；PLL 是否在 150 切档时被重新 configure/toggle、锁到多少，取决于 phy enable 路径是否在切档时重跑——cmd 切档通常不重跑 phy_enable（INFERENCE，基于 mgr_phy_control_enable 是 enable 序列而非切档序列；切档时 clk req_state 是否触发 hs_clk_start 重编程 NOT TESTED）。

## 7. 三层区分

| 层 | 已证 | 未证 |
|---|---|---|
| host clock 编程（记账） | FACT：host_cfg+0x88=1595833333、ctrl+0x590 缓存、set_link 存 entry、hs_clk_start clk_set_rate 调用链完整；无 144 钳制 | NOT TESTED：150 切档时 hs_clk_start 是否实际重跑；clk summary 实际值 |
| PHY PLL 锁定 | FACT：3nm toggle 有状态位轮询+超时 -110+lock failed 日志；set_rate stub ⇒ 频率靠 configure/toggle 编程；recalc 真读分频/VCO 寄存器 | NOT TESTED：150 时 PLL 是否 relock、VCO 实际频率、lock failed 日志有无；UNKNOWN：SSC 深度、VCO 上限 |
| 面板接收 | FACT：PHY timing 寄存器 commit 无读回；计数沿用 144、时长 -4%；DDIC 命令序列沿用 144（005/006） | UNKNOWN：RM69390/NT72325 接收端 hs_prepare/clk_zero 地板、CDR 锁定范围；NOT TESTED：TE/光学、DSI error 计数 |

INFERENCE：干净锁定 ~144.9 而非花屏/黑屏/链路错误，更像配置层无 150 表示（005 二分 + 006 克隆 priv）而非 PHY SI 失效；但这是症状学推断，不是排除证明。PHY 层真正未闭合的只有两点：(1) PLL 实际频率未读回，(2) 面板接收裕量未知。

## 8. 最小只读下一步（不执行，仅建议）

1. 150 请求状态下读 clk summary / `clk_get_rate` byte_clk（debugfs clk 或既有 dump_clks_state 面 `dsi_display_dump_clks_state@0x16c860`），与 144 档对照：199.48 vs 191.5MHz 直接判 PLL 是否真变频。recalc 读硬件寄存器，是真证据。
2. dmesg grep `lock failed` / `DSI_PLL` 于 120→144→150 切换窗口。
3. lcm_fps 三档对照（002 §6 / 003 步骤）与上两项同窗采集，分离 PLL 变频与扫描变频。

## 证据表（本轮新增/修正）

| 结论 | 等级 | 依据 |
|---|---|---|
| PHY v7.2 / PLL 3nm / SSC down-spread | FACT | dtbo-entry24 fragment@84 phy0/phy1 节点 compatible/pll-label/ssc-mode |
| set_timing_params 只缓存、commit 才写；切档 commit=0 | FACT | @0x13dac0；调用点 0x169de0/0x169e24 w3=0，pre_kickoff 0x16b024 commit=flags bit3 |
| config_dynamic_refresh 仅 vid 路径 | FACT | 调用点仅 dynamic_clk_switch_vid 0x16f9e0/0x16fa08 |
| update_phy_timings 按 bit_clk 现算、cmd 切档不调用 | FACT | @0x13d61c；calculate @0x145dd4 Mbps 换算 0x145f28；调用点 4 处全表 |
| set_link_frequencies 只存值不编程 | FACT | @0x1803d4 stp [entry+0xe8]，无 clk_set_rate |
| byte/pixel clk set_rate 为 stub | FACT | ops .rodata+0x81a98；stub @0x14b37c/388/394 mov w0,#0;ret |
| PLL lock 轮询+超时 -110 | FACT | dsi_pll_3nm_toggle@0x14f918 轮询 base+0x1b0 bit0，0x14fbc0 起 lock failed |
| recalc 真读硬件分频 | FACT | byteclk_recalc @0x14b828 读 base+0x10&0xf |
| commit 14 字节→PHY +0xb4..0xe8 无读回 | FACT | v7_2 commit @0x14452c |
| timing 计数 UI 计量 | INFERENCE | calculate ns 规格×Mbps；DT 两档计数随 clk 缩放 |
| 逐 index 语义 | UNKNOWN | 未解码 calculate 栈表顺序 |
| PLL 150 实际锁定频率 | NOT TESTED | 需 clk summary/lock 日志 |
| 面板接收裕量 | UNKNOWN | 无手册、无 error 计数 |

---

## 10. 四级证据表（汇总）

| 级别 | 结论 |
|---|---|
| FACT | init 五页四档相同、无随帧率字段；f1a3/fbaa 只在 res-switch；NT72325 读回无 TX/扫描字段；setIoctlUseCase 第二调用点死路径；无隐藏 150 表；PHY v7.2/pll_3nm、cmd 切档不重算 timing、set_link 只记账、clk set_rate stub、PLL lock 轮询存在；公开规格 1–144Hz |
| INFERENCE | 锁约 144.9 主因仍是配置层无 150 表示；PHY -4% 时长不像锁因（非排除证明）；FE 页选层判读（异型号一致 0xFE 页选） |
| UNKNOWN | RM69390 OSC/PLL/OTP 寄存器图与熔丝、面板物理上限、五页语义、NT72325 魔数/保留位/低位语义、面板接收裕量 |
| NOT TESTED | lcm_fps 三档、clk summary byte_clk@150、PLL lock failed 日志、寄存器读回、TE/光学实测、FPS-match 真机触发 |

## 11. 尚未解决的问题

OSC/PLL/OTP 能力、物理上限、150 时 NT72325 内部状态、PLL 是否真变频——四问本轮均未关闭，缺的是运行时只读证据与原厂资料，不是更多静态猜测。

## 12. 下一步最小只读步

150 状态同窗：lcm_fps 三档对照 + clk summary byte_clk（199.48 vs 191.5MHz 判 PLL 变频）+ dmesg grep lock failed + logcat HAL usecase 行。静态侧仅剩五页地址段结构统计与 dvt2/1p3h/base 同页核查，价值低于运行时证据。
