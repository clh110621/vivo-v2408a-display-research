# RM69390 dvt1 vs dvt3 init 与时序完整对比（只读研究 C）

> 日期：2026-12-29。只读解析，未改任何分区/文件（本证据文件除外）。
> 标注：**FACT** = 本次解析 dtb 直接读到；**INFERENCE** = 由 FACT 推导、未实机验证；**UNKNOWN** = 材料内无证据。
> 任务材料路径修正：任务写的 `dtbo-entry24/25/26.dtb` 实际为 `~/workspace/vivo-screen-oc/dtbo-entry24.dtb` 等三个文件（无子目录）。

## 0. 材料与方法

| 项 | 值 |
|---|---|
| dtbo-entry24.dtb | 909,784 B，SHA-256 `d9d75d1c4f009d37948a58b54b8ac86f116c9f77ebab0ad90484b76b8102f023` |
| dtbo-entry25.dtb | 913,380 B，SHA-256 `df6c06bab43aad59a5efe021fc2efa9e117f92e04e7c71dbfb14617e02edab09` |
| dtbo-entry26.dtb | 920,049 B，SHA-256 `5bda950fb8060dda9819f37c701ace9c8f1d8495881318d3277898765236cce9` |
| 解析器 | `~/workspace/vivo-screen-oc/fdt.py` 的 `parse()`（FDT 结构块+字符串块） |
| panel24.txt | entry24 的 **base 节点**（无后缀）转储：只有 `timing@120hz` 一档（1314 MHz、on-command 494 B），不是 dvt1/dvt3，仅作对照背景 |
| ANALYSIS.md | 既有结论交叉核对（active=dvt3、lcm_software_id=0x82 等，见 §8） |

**FACT**：三份 dtb 中 pd2408 的 dvt1 子树（16 节点）与 dvt3 子树（14 节点）分别逐字节一致（子树内容哈希 dvt1 `71be5eeb0c31ac22…`、dvt3 `0e1b0509df3c8a54…`，三 entry 相同）。下文以 entry24 为准，三 entry 无差异。

**FACT**：节点路径（fragment@84 overlay 下 `qcom,mdss_mdp@ae00000/`）：
- dvt1：`qcom,mdss_dsi_pd2408_boe_rm69390_144hz_wqhd_plus_dsc_cmd_dvt1`（根 91 属性，10 个 timing 子节点）
- dvt3：`qcom,mdss_dsi_pd2408_boe_rm69390_144hz_wqhd_plus_dsc_cmd_dvt3`（根 97 属性，8 个 timing 子节点）

**FACT**：DSI 命令属性解码格式为 7 字节头 `dtype,last,vc,ack,wait,dlen_hi,dlen_lo` + payload；全部命令属性均可整除解码无残尾。下文 payload 以十六进制小写连写（如 `fe98`、`8a10`），`wN` = 头里 wait=N（ms）。

**INFERENCE**：`fe XX` 为页选（page select），其后命令落在该页寄存器空间——依据是既有逆向/实测记录（ANALYSIS.md）与序列结构本身，dtb 内无页语义定义。

## 1. Timing 节点清单

| timing | dvt1 | dvt3 |
|---|---|---|
| wqhd_120 / wqhd_90 / wqhd_60 / wqhd_144 | ✔ 完整（63/63/63/61 属性） | ✔ 完整（68/68/68/66 属性） |
| wqhd_120_1pulse / wqhd_60_1pulse | ✔（60 属性，缺 phy-timings/topology/xfer，见 §3） | ✔ 完整（69 属性） |
| fhd_120 / fhd_90 / fhd_60 / fhd_144 | △ 桩节点：仅 3–4 属性（phy-timings、topology、部分 xfer），无 framerate/clockrate/宽高/任何命令 | ✘ 无此名 |
| fhd_120_tc / fhd_144_tc | ✘ | ✔ 完整（67 属性，1080×2376） |

**FACT**：dvt1 的 4 个 fhd 桩节点 phy-timings 与 dvt3 对应档相同（120/90/60 档 `001c07071716070708020400180c`，144 档 `0021080819170808090204001c0d`），topology 均 `[2,2,1]`、default-topology-index 0；fhd_144 桩缺 `qcom,mdss-mdp-transfer-time-us`，其余 3 个为 7400。
**UNKNOWN**：dvt1 fhd 桩节点在驱动里如何补全/是否被枚举（dtb 内无继承标记）；dvt3 `_tc` 后缀含义。

## 2. 标量时序逐项 diff（共同 6 个 wqhd timing）

**FACT**：以下在 dvt1/dvt3 间**逐字节相同**（6 个共同 timing 全同，除注明者）：

| 属性 | 60/90/120/120_1pulse/60_1pulse | 144 |
|---|---|---|
| panel-width × height | 1440 × 3168 | 1440 × 3168 |
| panel-framerate | 60/90/120（按档） | 144 |
| panel-clockrate | 1,201,000,000 Hz | 1,532,000,000 Hz |
| h-front/back-porch、h-pulse-width | 45 / 60 / 8（1pulse 档 hfp=52@120、53@60，两变体同） | 45 / 60 / 8 |
| v-front/back-porch、v-pulse-width | 8 / 8 / 8 | 8 / 8 / 8 |
| h/v border、h-sync-pulse、h-sync-skew | 全 0 | 全 0 |
| panel-jitter | [4, 1] | [4, 1] |
| panel-phy-timings (14 B) | `00280a0b1b1a0a0b0a020400210f` | `00350d0d1f1c0d0d0c0204002a12` |
| DSC | slice 720×22、slice-per-pkt 1、bpp 8、bpc 10、block-prediction 开、compression-mode `dsc` | 同左 |
| display-topology / default-topology-index | [2,2,1] / 0（dvt1 两个 1pulse 档缺失，见下） | [2,2,1] / 0 |
| mdp-transfer-time-us | 7400（144 档两变体均缺失；dvt1 1pulse 档缺失） | 缺失 |
| vivo,panel-dsi-auto-mode | 空属性（bool）在 60/90/120/1pulse 档，144 档两变体均无 | 无 |
| vivo,panel-mode-flag | [4] 仅两个 1pulse 档，其余无 | 无 |
| qcom,disable-rsc-solver | 空属性，6 档全有 | 有 |
| cell-index | 两变体 6 档均无此属性 | 无 |

**FACT**：标量差异只有「dvt3 有、dvt1 无」一类，无一处同名不同值：

| 属性 | dvt1 | dvt3 | 范围 |
|---|---|---|---|
| `qcom,dsi-mode-te-width-us` | 缺失 | 156（60/90/120/1pulse）、131（144） | 6 档 |
| `qcom,panel-roi-alignment` | 缺失 | [1440,22,1440,22,1440,22] | 6 档 |
| `qcom,partial-update-enabled` | 缺失 | `single_roi` | 6 档 |
| `qcom,mdss-dsi-panel-phy-timings` | 1pulse 两档缺失（其余档与 dvt3 同值） | `00280a0b…210f` | 1pulse |
| `qcom,display-topology` / `default-topology-index` / `mdp-transfer-time-us` | 1pulse 两档缺失 | [2,2,1] / 0 / 7400 | 1pulse |

**FACT**：dvt3 独有 fhd_tc 两档标量：1080×2376，hfp/hbp/hpw=45/61/8，v=8/8/8，jitter [4,1]，DSC slice 540×22（其余 DSC 同 wqhd），mode-flag [5]，te-width 156@120 / 131@144，clockrate 825,000,000@120 / 964,000,000@144，phy-timings 见 §1，xfer 7400@120 / 缺失@144，无 auto-mode、无 disable-rsc-solver。

**INFERENCE**：两变体主机侧时序（porch/clock/phy/DSC）是同一套，差异不在 DSI 主机时序，而在面板命令序列与功能开关属性。150 Hz 锁帧若与变体有关，嫌疑不在本节标量。

## 3. 命令属性 SAME/DIFF 矩阵（共同 6 timing，模式一致）

**FACT**：每档属性并集 66–69 个，其中相同 57–60 个、不同 8 个（普通档）/12 个（1pulse 档，多出的 4 个即 §2 的 phy/topology/xfer 缺失）。命令类：

| 命令属性 | dvt1 | dvt3 | 判定 |
|---|---|---|---|
| `qcom,mdss-dsi-on-command`（init） | 3349–3368 B / 358–360 条 | 11081–11100 B / 821–823 条 | **DIFF**（§4） |
| `qcom,mdss-dsi-timing-switch-command` | 100–119 B / 11–13 条 | 45–64 B / 5–7 条 | **DIFF**（§5） |
| `qcom,mdss-dsi-res-switch` | **缺失**（但有 `res-switch-state=dsi_hs_mode`） | 181–199 B / 20–22 条 | **DIFF**（§6） |
| `qcom,mdss-oled-aod-off-command` | 65–84 B / 7–9 条 | 64–83 B / 7–9 条 | **DIFF**（§7，差 c6/bc 一格） |
| `qcom,mdss-oled-aod-normal-off-command` | 缺失 | 54–73 B / 6–8 条 | **DIFF**（§7） |
| `qcom,mdss-dsi-higher-fps-command` | 27 B/3 条 `fe40;75f2;fe00` | 同 | SAME |
| `qcom,mdss-dsi-normal-fps-command` | 27 B/3 条 `fe40;75fb;fe00` | 同 | SAME |
| `qcom,mdss-dsi-asic-wqhd-fps120-commands` | `52ff3c8c` | 同 | SAME |
| `qcom,mdss-dsi-asic-wqhd-fps144-commands` | `52ff34d0` | 同 | SAME |
| `qcom,mdss-dsi-asic-fps120-commands` | `52ff34d0`（注意：非 wqhd 版 120 也是 34d0） | 同 | SAME |
| `qcom,mdss-dsi-asic-fps144-commands` | `52ff34d0` | 同 | SAME |
| `qcom,mdss-dsi-off-command` | `fe00;8a11;28(w68);10(w68)` | 同 | SAME |
| aod-on / aod-normal-on / aod-on-display-on / display-on / aod-exit-before-off / udr-hbm-on/off | — | — | 全部 SAME（逐字节） |
| gte-on、seed-crc 全部 7 个 | 空属性 | 空属性 | SAME |
| 全部 `*-command-state` / `*-state` | on/timing-switch/off = `dsi_lp_mode`；res-switch/default/gte/seed-crc/auto-mode-min-fps = `dsi_hs_mode` | 同 | SAME |

**FACT**：ASIC 四件套在每个 timing 节点内都重复存放且值不随所在档变化（120 档节点里也有 fps144 的 `52ff34d0`）；higher/normal 同理每档一份、值恒定。

## 4. init（on-command）完整对比

### 4.1 规模与结构

| | dvt1 | dvt3 |
|---|---|---|
| 144/90 档 | 3349 B / 358 条 | 11081 B / 821 条 |
| 60/120/1pulse 档 | 3368 B / 360 条 | 11100 B / 823 条 |
| dtype 分布 | 0x39×356 + 0x05×2（144 档） | 0x39×819 + 0x05×2 |
| payload 长度分布（144） | 2 B×353、3 B×2、1 B×2、129 B×1 | 2 B×789、129 B×23、201 B×3、103 B×1、69 B×1、9 B×1、3 B×1、1 B×2 |
| wait>0 | 仅 2 处：第 4 条 129 B DSC 表 `fd11…` wait=2；末尾 `11`(sleep out) wait=120，后接 `29`(display on) | 同位置、同值、同 payload |
| 唯一 payload 数（144） | 332 | 730（仅 dvt1 有 55 种、仅 dvt3 有 478 种） |
| 序列相似度（payload 序列 difflib ratio） | — | 0.502–0.504 |

**FACT**：两变体 init 前 116 条 payload 完全相同（144 档第 98 条 `555c` 仅 ack 字节不同：dvt1 0x40、dvt3 0x00），首个 payload 分歧在第 117–120 条（fe98 页内）：dvt1 `c60d;c737;cb01;ce08` vs dvt3 `c60c;c7d4;cb01;ce48`。末尾共同后缀仅 `11(w120);29` 两条；其前 dvt1 尾段为 `fe76;4324;fe77;4324;fe00;fa01;2f04;c208;3500;510000`，dvt3 尾段为 `fe49;6140;fe40;e402;e621;e722;ee2a;f022;f322;fe00`（dvt1 独有 `fa01/2f04/c208/3500/510000`，dvt3 无此亮度尾段）。

**FACT**：按 `fe` 页统计的命令条数（144 档；页归属 = 最近一次 `fe XX` 之后）：

| 页 | dvt1 | dvt3 | | 页 | dvt1 | dvt3 |
|---|---|---|---|---|---|---|
| fed2 | 93 | 93 | | fe4a | 135 | 155 |
| fe00 | 14 | 49 | | fe82 | 0 | **186** |
| fed0 | 11 | 11 | | fe5a | 0 | **71** |
| fe40 | 16 | 27 | | fe85 | 0 | **34** |
| fe42 | 17 | 29 | | fef3 | 3 | 38 |
| fe98 | 17 | 25 | | fe9b | 3 | 10 |
| fe49 | 13 | 15 | | fea1 | 0 | 6 |
| fe44 | 2（120/60 档 4） | 2（120/60 档 4） | | fe76/fe77 | 2/2 | 6/4 |
| fe45/fe1a/fe6b/fe22/fe62/fe60/fe63/fefd/fea0 | 2/5/2/2/9/2/2/2/2 | 同左 | | fed1/fe8b/fe79/fea5/fee8/fe53/fef2/fef9 | 0 | 3/5/2/2/4/2/7/2 |
| fed4 | 2 | 5 | | | | |

**FACT**：dvt3 比 dvt1 多出的约 463 条主要来自 dvt1 完全没有的页 fe82（186 条）、fe5a（71）、fe85（34）及 fef3/fe4a/fe00 的扩充；dvt3 独有 22 条额外 129 B 长 payload 与 3 条 201 B、1 条 103 B、1 条 69 B（dvt1 长 payload 只有开头 DSC 表 1 条）。序列对齐（difflib opcodes）显示差异以「dvt3 插入大块」为主：最大两块插入 265 条与 94–96 条，另有 73 条替换块；同值替换多为单条寄存器值不同（如上 c6/c7/ce）。
**INFERENCE**：fe82/fe5a/fe85 等大块+长表形态像 gamma/校准/补偿表（dvt3 标定更全或面板批次不同），dtb 无注释，不能定性；与帧率的关系 UNKNOWN。
**FACT**：帧率相关格在 init 内的位置（144 档）：dvt1 第 201–204 条 `fe98;c60cd4;cb01;fe00;8a10`（8a 在 fe00 页）；dvt3 第 593–596 条 `fe98;cb01;fe00;bc01;8a10`。即 init 里同样是「dvt1 有 c6 三字节、无 bc；dvt3 有 bc01、无 c6」。dvt1 init 无 `bc01`（仅 fe40 页 `bc02`，两变体共有）；dvt3 init 无 `c60cd4`。dvt1 的 fe4a 页在 init 中段（第 205 条起 `fe4a;010f;4a60…`，含 `6202` 等），dvt3 fe4a 出现两次（第 507、597 条起），但无 `6202`。
**FACT**：变体内跨档 init 差异（两变体同构）：60/120 档比 144 多插 `fe44;497c3e`（1pulse 档 `496c2a`），60 档 `cb01→cb02`、`8a10→8a15`，120 档 `8a10→8a11`，90 档 dvt1 `c60cd4→c6113c`+`8a13` / dvt3 `bc01→bc02`+`8a13`。dvt3 fhd_tc init 与 wqhd 同档仅差 2 格（`b612→b652`、`0200→0201`）。

## 5. timing-switch 逐档全序列

**FACT**（payload 序列，`;` 分隔）：

| 档 | dvt1（11–13 条） | dvt3（5–7 条） |
|---|---|---|
| 144 | `fe4a;6202;8702;a302;c902;fe98;c60cd4;cb01;fe00;8a10;0200` | `fe98;cb01;fe00;bc01;8a10` |
| 90 | `fe4a;6202;8702;a302;c902;fe98;c6113c;cb01;fe00;8a13;0200` | `fe98;cb01;fe00;bc02;8a13` |
| 120 | `fe4a;6202;8702;a302;c902;fe44;497c3e;fe98;c60cd4;cb01;fe00;8a11;0200` | `fe98;cb01;fe44;497c3e;fe00;bc01;8a11` |
| 60 | `fe4a;6202;8702;a302;c902;fe44;497c3e;fe98;c60cd4;cb02;fe00;8a15;0200` | `fe98;cb02;fe44;497c3e;fe00;bc01;8a15` |
| 120_1pulse | 同 120 但 `496c2a` | 同 120 但 `496c2a` |
| 60_1pulse | 同 60 但 `496c2a` | 同 60 但 `496c2a` |
| fhd_120_tc / fhd_144_tc | （桩节点无此属性） | 与 wqhd_120 / wqhd_144 逐字节同 |

**FACT**：共同骨架 = `fe98;cb(01/02)` +（60/120 档 `fe44;49xxxx`）+ `fe00;8a(10/11/13/15)`；8a 值、cb 值、49 值两变体逐档相同。dvt1 独有：前置 fe4a 页四格 `6202;8702;a302;c902`（值恒定不随档）、fe98 页 c6 三字节（`c60cd4`，90 档 `c6113c`）、末尾 fe00 页 `0200`。dvt3 独有：fe00 页 `bc01`（90 档 `bc02`）紧贴 8a 之前。dvt1 无 bc、dvt3 无 fe4a 前置/c6/0200。
**INFERENCE**：`0200` 在 dvt3 只出现在 res-switch 中段（见 §6），dvt1 把它放在 timing-switch 末尾——两变体「提交/生效」格位置不同仅为形态观察，语义 UNKNOWN。

## 6. res-switch（仅 dvt3）

**FACT**：dvt1 六个 wqhd timing 均无 `qcom,mdss-dsi-res-switch` 属性（仅有 state 属性）；dvt3 八个 timing 全有。dvt3 全序列：

| 档 | res-switch（20–22 条） |
|---|---|
| wqhd_144 | `fe98;cb01;fe00;bc01;fe44;7180;4d3f;7800;7900;fe00;8a10;0200;f1a3;fe44;7100;4d00;7809;79cf;fe00;8a10;fbaa(w15)` |
| wqhd_120 | `fe98;cb01;fe00;bc01;fe44;497c3e;7110;4edf;7800;7900;fe00;8a11;0200;f1a3;fe44;7100;4e00;7809;79cf;fe00;8a11;fbaa(w18)` |
| wqhd_90 | `fe98;cb01;fe00;bc02;fe44;7101;5067;7800;7900;fe00;8a13;0200;f1a3;fe44;7100;5000;7809;79cf;fe00;8a13;fbaa(w24)` |
| wqhd_60 | `fe98;cb02;fe00;bc01;fe44;497c3e;52ef;7800;7900;fe00;8a15;0200;f1a3;fe44;5201;7809;79cf;fe00;8a15;fbaa(w18)` |
| 1pulse 两档 | 同对应档，`497c3e→496c2a` |
| fhd_120_tc / fhd_144_tc | 同 wqhd 对应档，仅 `0200→0201` |

**FACT**：res-switch = timing-switch 骨架（前 4 条）+ fe44 页帧时序组（71/4x/78/79 或 60 档 52ef）+ `fe00;8a;0200;f1a3` + fe44 清零组 + `fe00;8a;fbaa(wait)`。fe44 组随档变化：144=`7180/4d3f`、120=`7110/4edf`、90=`7101/5067`、60=`52ef`（无 71/4x 对）。
**UNKNOWN**：dvt1 无 res-switch 时驱动切分辨率/切档走哪条路径（timing-switch 兜底？type9 空集？），dtb 本身不说明；与 ANALYSIS.md 中「type9 从未发送、实际走 type21」的实测记录对应关系需驱动侧证据，本研究不下结论。

## 7. AOD-off 类差异

**FACT**（144 档为例，余档同构、仅 49/cb/bc/8a 随档）：
- aod-off：dvt1 `fe98;c60cd4;cb01;fe00;8a10;510000;3800` vs dvt3 `fe98;cb01;fe00;bc01;8a10;510000;3800`——仍是 c6↔bc 一格之差。
- aod-normal-off：dvt1 缺失；dvt3 = aod-off 去掉 `510000`。
- aod-on / aod-normal-on 两变体逐字节相同，均含 `fe44;496c2a;fe98;c60cd4;cb01;fe00;8a1f;…`——**注意**：dvt3 的 aod-on 里也有 `c60cd4`，c6 并非 dvt1 专有寄存器，只是 dvt3 在 timing-switch/init/aod-off 中不写它。

## 8. 根节点属性 diff（91 vs 97，并集 99，相同 82，差异/缺失 17）

**FACT** 差异项：

| 属性 | dvt1 | dvt3 |
|---|---|---|
| phandle | 302 | 304 |
| qcom,mdss-dsi-panel-name | `…_dvt1 panel` | `…_dvt3 panel` |
| vivo,panel-lcmid-sequence | [48,203, 49,195, 50,715, 51,207, 53,971] | [48,203, 48,130, 49,195, 50,715, 51,207, 52,1227] |
| qcom,mdss-brightness-max-level / dsi-bl-max-level | 8012 | 7707 |
| vivo,panel-hbm-max-brightness | 8048 | 7707 |
| vivo,panel-110nit-brightness | 2047 | 2936 |
| vivo,panel-normal-max-brightness / pre-off-brightness | 缺失 | 7032 / 7032 |
| qcom,mdss-dsi-lp11-init | 有（空） | 缺失 |
| vivo,panel-reset-after-lp11-init | 缺失 | 有（空） |
| vivo,boostbypass-support | 有 | 缺失 |
| qcom,mdss-disable-cesta-hw-sleep | 缺失 | 有 |
| vivo,panel-dbi-error-check-support / dbi-error-gpio | 缺失 | 有 / [0xffffffff,88,0] |
| vivo,panel-higher-fps-support | 缺失 | 有 |
| vivo,panel-partial-update-support | 缺失 | 有 |

**FACT** 相同项要点（82 项）：ddic-name `rm69390`、project `pd2408`、nvt-chip-enable、ltpo-support/config-version=2/ddic-refresh-monitor v2/hw-frame-insert、fps-te-high-time-table [60,9000,90,800,120,800,144,800]、mipi-strength-level 136、aod-brightness 2018、dc-dimming、reset-sequence [1,10,0,10,1,10]、panel-status-command/value（reg_read，值 156）、lane-map/traffic-mode/bpp=30/color-order、电源 regulator 与 gpio、物理尺寸 72×158、after-displayon-delay 42000 µs。
**FACT**：lcmid-sequence 中 dvt3 含 (48,130) 即 0x30→0x82，与 ANALYSIS.md 记录的实机 `lcm_software_id=0x82`、bootargs 选 dvt3 一致；dvt1 无 0x82 条目（末项 53,971=0x35,0x3cb）。
**INFERENCE**：lcmid-sequence 为「寄存器→期望值」匹配表、据此选变体——形态推断，dtb 无定义。

## 9. 电源/复位子节点

**FACT**：`vivo_panel_power_on`、`vivo_panel_reset_low`、`vivo_panel_reset` 两变体逐字相同；`vivo_panel_power_off` 仅一处延时不同：regulator disable 后 dvt1 `delay,usleep 3000 3100` vs dvt3 `5000 5100`，余同。

## 10. 结论汇总

**FACT**：
1. 主机时序（clockrate/framerate/porch/phy-timings/DSC/拓扑）两变体完全相同；150 相关主机参数无变体差异可借。
2. higher/normal/ASIC/off/AOD-on 等命令逐字节相同；8a/cb/49 帧率格逐档相同。
3. 真差异集中四处：(a) init 规模与内容（358 vs 821 条，dvt3 多 fe82/fe5a/fe85 等整页表）；(b) timing-switch 形态（dvt1 fe4a 前置+c6+0200 收尾，dvt3 bc 贴 8a）；(c) res-switch 仅 dvt3 有（fe44 帧时序组只在这里完整出现）；(d) 功能开关与亮度标定（partial-update/higher-fps-support/dbi-error 仅 dvt3，lp11-init/boostbypass 仅 dvt1，亮度上限不同）。
4. dvt1 fhd 为桩节点、dvt3 fhd_tc 为完整节点；dvt1 1pulse 档缺 phy/topology/xfer，dvt3 补齐——dvt3 是更「完整/新」的配置集。

**INFERENCE**：dvt3 相对 dvt1 是同一面板的后期标定版（更多校准表、补齐 res-switch 与 partial-update），而非不同 DDIC；帧率机制骨架（8a 分频+cb+49+ASIC+higher）两版一致，dvt1 序列不能直接当 dvt3 的「解锁配方」，但 fe4a 前置四格与 c6 是 dvt3 从未在切档路径写过的已知值格（init/aod-on 中 c6 有出现），属未排除的差异轴。

**UNKNOWN**：
- fe4a 页 62/87/a3/c9=02、c6 三字节、bc、0200/f1a3/fbaa 各自的寄存器语义与是否参与帧率锁定。
- dvt3 init 多出的 fe82/fe5a/fe85 等表是否含帧率/OSC 相关格（未逐条语义解码，仅页级统计）。
- dvt1 无 res-switch 时的实际切档路径；fhd 桩节点枚举行为；`_tc` 含义。
- 本对比为 dtb 静态证据，未做真机验证；active=dvt3 依据 ANALYSIS.md 的 bootargs 记录，本研究未复测。
