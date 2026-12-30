// SPDX-License-Identifier: GPL-2.0
/*
 * vivo_oc150v27 - multi-variant 150Hz trial ko for vivo V2408A
 * (RM69390, stock 144Hz). Memory only: no partition writes, no
 * autostart, manual insmod by owner, reboot = rollback.
 * rmmod does NOT undo the appended 150 mode; reboot to restore.
 *
 * Base = v19 (variants 0..19 unchanged in meaning, cb/bc never
 * written by new variants) plus fe44 150Hz-extrapolated variants
 * 20/21. v19 background:
 * FIX1 higher: stock type130 is fe40/75f2/fe00 count3; v18
 *   inserted only fe40/75f2 so 8a landed on the fe40 page.
 *   v19 inserts the whole triple before 8a (type21 count 5->8),
 *   8a back on fe00 page.
 * FIX2 usecase: v18 armed only 2 get_usecase_id returns, the 3rd
 *   (return 0) escaped. v19 forces EVERY return inside the
 *   mipicmd window (depth counter, entry/return kretprobe pair).
 * FIX3 OSC: v18 panel-pointer equality gate never passed (other
 *   panel in log). v19 drops equality, gates on pending150 +
 *   boolean arg (0/1) and logs panel/saved/vivo/cur_refresh.
 * FIX4 tx diag payload detail for types 4/9/20/21/22/130/132/
 *   186/187 (v18 only 9/21/130/132).
 * NEW variants (type9 res-switch is never sent on same-width
 * tier switch, v448==v44c; borrow empty type22 slot priv+0x210
 * which dsi_panel_post_switch always sends, restore empty on
 * any non-150 / non-type22 variant; cb01 in seq read-only,
 * never modified - cb00 turned screen green in v17):
 * 15 type9 whole: 144 res-switch seq as-is via type22
 *    fe98 cb01 fe00 bc01 fe44 7180 4d3f 7800 7900 fe00 8a10
 *    0200 f1a3 fe44 7100 4d00 7809 79cf fe00 8a10 fbaa(wait15)
 * 16 type9 + both type9 8a 10->0f (type21 8a stays stock)
 * 17 fe44 subset via type22: both fe44 blocks of type9
 *    (fe44 7180 4d3f 7800 7900 fe00 + fe44 7100 4d00 7809
 *    79cf fe00), no cb/bc/8a
 * 18 49 7c3e via type22: fe44 / 49 7c3e / fe00 (49 cmd from
 *    120Hz timing/res-switch fe44 page, absent at 144)
 * 19 fixed full combo: higher complete triple + usecase
 *    all-force + timing 8a0f on fe00 page + ASIC 32e1 (base)
 *    + type9 with both 8a=0f (plain type9 would re-send 8a10
 *    last in post_switch and undo the timing 8a0f)
 * NEW v20 variants 20/21 = variant17 fe44 subset shape (12 cmds
 * via type22, no cb/bc/8a) but fe44 values extrapolated to
 * 150Hz from dtbo dvt3 stock tiers. Stock fe44 block1:
 *   60: 49 7c3e, 52 ef, 78 00, 79 00 (no 71)
 *   90: 71 01, 50 67, 78 00, 79 00
 *   120: 49 7c3e, 71 10, 4e df, 78 00, 79 00
 *   144: 71 80, 4d 3f, 78 00, 79 00
 * block2 (restore) addr matches block1 4x/5x addr, value 00,
 * plus 71 00 where present, 78 09, 79 cf. 78/79 constant.
 * 71 value: 01/10/80 at 90/120/144, log2 = 0/4/7, near-linear
 * in fps (endpoint slope 7/54=0.130/fps, LSQ slope 0.1298).
 * 150: log2 = 7+6*0.130 = 7.78, 2^7.78 = 220 = 0xdc
 * (LSQ gives 226=0xe2, dc is the lower/conservative end).
 * 4x/5x: addr 52/50/4e/4d falls with fps; value ef/67/df/3f
 * is NOT monotonic alone, so do not extrapolate value alone.
 * Treating (addr<<8|value) as one falling quantity:
 * 52ef/5067/4edf/4d3f, last segment slope -416/24=-17.3/fps,
 * 150: 4d3f-6*17.3 = 4cd7 (4-pt LSQ 4ccb, same addr 4c).
 * 20 aggressive: fe44 71dc 4cd7 7800 7900 fe00 +
 *    fe44 7100 4c00 7809 79cf fe00 (block2 addr follows 4c)
 * 21 conservative: 71 halfway in log2 (7.58, 0xc0), 4d addr
 *    kept, value scaled by frame period 144/150:
 *    3f*144/150=60.5 -> 3c. fe44 71c0 4d3c 7800 7900 fe00 +
 *    fe44 7100 4d00 7809 79cf fe00 (block2 = stock)
 * Changed payloads are own tx_buf allocs; stock type9 payloads
 * are never modified. 17 (144 stock values) vs 21 vs 20 is a
 * single-axis fe44-value progression.
 * Variants 0..14: see v18 delivery notes (0 baseline, 1 8a,
 * 2 nvtchip diag, 3 fps_notify arg, 4 usecase, 5 higher,
 * 6 vivo484, 7 vivo454, 8 LTPO, 9 porch, 10 ASIC3344, 11 OSC,
 * 12 all, 13 conservative, 14 conservative+nvtchip); 4/5/11/12/
 * 13/14 inherit FIX1/FIX2/FIX3.
 * NEW v21 variants (v20 log vivo-oc_0_9zip.txt: variant21 cons
 * fe44 via type22 was sent BEFORE panel_switch/type21, not after
 * as the post_switch name implied: type22 tx at 2031.712964,
 * panel_switch diag 2031.713015, type21 tx 2031.713547; still
 * 144. Two suspects: order (fe44 before 8a10 timing) and block2
 * 71 00/4d 00 zeroing overwriting block1):
 * 22 fe44 cons AFTER type21: same 12-cmd cons seq appended into
 *    type21 expanded cmds after 8a (count 5->17, one tx:
 *    fe98 cb01 fe00 bc01 8a10 fe44 71c0 4d3c 7800 7900 fe00
 *    fe44 7100 4d00 7809 79cf fe00), type22 slot stays empty.
 * 23 fe44 cons FIRST BLOCK ONLY via type22 kind7 count6:
 *    fe44 71c0 4d3c 7800 7900 fe00, no block2 zeroing, order
 *    same as variant21 (single-variable vs 21).
 * 24 init/OSC diagnostic only, no panel writes beyond baseline:
 *    dtbo dvt3 on-command is identical at 60/90/120/144 except
 *    cb/bc/8a/49 tail, so no fps-varying OSC page evidence;
 *    dump live priv cmd_set table (types 0..191 non-empty
 *    state/count, small sets payloads, largest set fe-page
 *    transitions) + tx detail for all types, to locate the
 *    live init sequence and any OSC-page candidate.
 * NEW v22 variants (v21 log: var22 after+block2 and var23
 * before+first-only both truly emitted, still 144; missing
 * cell is after+first-only):
 * 25 fe44 cons first6 AFTER 8a in type21 count11, no block2
 * 26 same with 71dc (own tx_buf, 4d3c kept)
 * 27 same as 25 plus timing 8a0f (lock-90 risk, test last)
 * 24 unchanged init/OSC dump plus vivo struct field dump.
 * NEW v24 variant (v21 var22 after+block2-zeroing still 144;
 * v23 var25 no-block2 and var28 combo tail 7800/7900/fe00 both
 * lack the 7809/79cf commit pair, so neither excludes fe44;
 * true missing cell = 8a-after + keep 7809/79cf commit +
 * block2 71/4d rewritten to extrapolated values, not zeroed):
 * 30 same count17 seq as var22, only block2 two cmds differ:
 *    fe98 cb01 fe00 bc01 8a10 fe44 71c0 4d3c 7800 7900 fe00
 *    fe44 71c0 4d3c 7809 79cf fe00 (7100->71c0, 4d00->4d3c,
 *    own tx_bufs; cb01 stock read-only, never written).
 * NEW v25: var31..38 known-tier DOWN isolation at system144
 * (see down section), var39 display-IC/lane read-only diag
 * (nvtchip get_fps/data_rate/fps_init + host_cfg return
 * readback + phy timing args), var40/41 ALL-excluded combo
 * (8a0f+ASIC32e1 baseline+host_cfg clk+higher triple+
 * fe44 cons/aggr with commit+usecase force+vivo454/484+
 * LTPO+porch+OSC; cb/bc never written; RISK lock90/black,
 * test LAST after singles). Prior combos lacked: var28/29
 * no 8a0f/454/LTPO/porch/OSC/commit, var12 no fe44/higher-
 * triple-fix/usecase-window, var19 no commit/454/484/porch.
 * NEW v26 (v25 log vivo-oc_0_rnt9.txt + retest vivo-oc_1_sl6g.txt):
 * var31 res120 whole pulled scan to 120 (down-isolation POSITIVE);
 * var39 first 120 was that var31 residue + same-tier switch not
 * re-sending type21, retest var39 = 144 normal (39 diag itself
 * does not change fps; baseline clk/host_cfg/ASIC fix already
 * applies to 39, log 1004.358 clk fix + host_cfg RETURN present).
 * var20 aggr fe44 type22 count12 truly sent, still 144.
 * var27 count11 8a0f+fe44 cons truly sent, locked 90 (8a0f).
 * var40/41 FALSE NEGATIVE bug: timing_fix set shared 8a tx to 0f
 * BEFORE full_prepare validated stock 8a10, so full-prep FAILed,
 * higher+fe44+commit never sent, type21 stayed count5; lock90 was
 * 8a0f alone. Fixes: down/full prepare at append (before any
 * timing_fix) + early prepare in set_mode before timing_fix +
 * full/after/down stock check accepts known 8a10/8a0f residue +
 * full_apply explicitly sets shared 8a to its want value.
 * 42 full cons but 8a stays 10 (else = 40), 43 full aggr 8a=10
 * (else = 41): most promising cells, test first.
 * 44 aggr fe44 after+commit count17: fe98 cb01 fe00 bc01 8a10
 * fe44 71dc 4cd7 7800 7900 fe00 fe44 7100 4c00 7809 79cf fe00
 * (30 shape, aggr values, 8a unchanged). 31..38/39/24/20/27
 * meanings unchanged. cb/bc never written (stock read-only).
 * NEW v27 (v26 log vivo-oc_0_kjiv.txt): var42/43 full cons/aggr
 * 8a10 count20 truly emitted, still 144; var44 aggr after+commit
 * count17 truly emitted, still 144; var40/41 untested. var31
 * res120 whole = down-isolation POSITIVE (scan pulled to 120);
 * var33/35/37 subgroups untested, retained unchanged. Missing
 * cell = WHOLE res-switch (type9) shape extrapolated to 150:
 * 45 cons / 46 aggr, spliced into type21 (replace type21 cmds,
 * same slot/mechanism as positive var31 and var40-44; NOT type22,
 * which is sent BEFORE panel_switch/type21 and would be followed
 * by stock type21 page switches). One type21 tx count21:
 * fe98 cb01 fe00 bc01 fe44 <71/4x> 7800 7900 fe00 8a10 0200
 * f1a3 fe44 <71/4x> 7809 79cf fe00 8a10 fbaa(wait15 stock).
 * Both fe44 blocks carry the extrapolated pair (cons 71c0/4d3c,
 * aggr 71dc/4cd7) + 7809/79cf commit kept, like var30/42/43
 * commit cell (no block2 zeroing confound); cb01/bc01/both 8a10/
 * 0200/f1a3/fbaa-wait15 stock unchanged. Vs var42/43 the delta
 * is whole-shape order + 0200/f1a3 + 2nd 8a10 + fbaa, and no
 * higher/454/484/LTPO/porch/OSC/usecase-force; baseline clk/
 * host_cfg/ASIC32e1 still applies. Own tx_bufs, fail-closed,
 * restore stock type21 on any non-(150+45/46) switch and exit.
 * DS pro review: block2 extrapolated-vs-zeroing is its own axis,
 * so 47 cons / 48 aggr = same whole shape but block2 stock
 * zeroing (47: 7100/4d00, 48: 7100/4c00 addr-follows), test
 * only if 45/46 negative; 45<->46/47/48 direct switch restores
 * the active res seq before applying the next (oc_res150_apply),
 * orig cmds are never written (own tx_bufs).
 * Switch: echo N > /sys/module/vivo_oc150v27/parameters/variant
 * then 144 -> 150 (31..38: 120 -> 144). Panel firmware hard cap
 * cannot be a variant.
 * Offsets: cmd_set 24B (+4 state, +8 count, +0x10 cmds), cmd
 * 64B (+8 tx_len, +0x10 tx_buf, +0x2c delay). type9 priv+0xd8,
 * type21 priv+0x1f8, type22 priv+0x210, type130 priv+0xc30,
 * type186 priv+0x1170, type187 priv+0x1188.
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/kprobes.h>
#include <linux/ptrace.h>
#include <linux/atomic.h>
#include <linux/types.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/workqueue.h>
#include <linux/moduleparam.h>

#define TAG "vivo-oc: "
#define MODE_SIZE 0xe8
#define MAX_MODES 32
#define TARGET_REFRESH 150
#define TARGET_CLK 1595833333ULL
#define STOCK144_CLK 1532000000ULL
#define VARIANT_MAX 48

/* feature bits */
#define F_8A		(1u << 0)
#define F_BC		(1u << 2)
#define F_HIGHER	(1u << 3)
#define F_484		(1u << 4)
#define F_454		(1u << 5)
#define F_LTPO		(1u << 6)
#define F_PORCH		(1u << 7)
#define F_ASIC3344	(1u << 8)
#define F_OSC		(1u << 9)
#define F_NVT_ARG	(1u << 10)
#define F_NVT_USECASE	(1u << 11)
#define F_NVT_DIAG	(1u << 12)
#define F_TYPE9		(1u << 13)
#define F_TYPE9_8A	(1u << 14)
#define F_FE44		(1u << 15)
#define F_49		(1u << 16)
#define F_FE44_AGGR	(1u << 17)
#define F_FE44_CONS	(1u << 18)
#define F_FE44_AFTER	(1u << 19)
#define F_FE44_FIRST	(1u << 20)
#define F_INIT_DUMP	(1u << 21)
#define F_FE44_AFTER_FIRST (1u << 22)
#define F_FE44_AFTER_DC	(1u << 23)
#define F_COMBO28	(1u << 24)
#define F_FE44_AFTER_COMMIT (1u << 25)
#define F_DOWN		(1u << 26) /* v25 known-tier downclock isolation, var31..38 */
#define F_DIAG39	(1u << 27) /* display-IC + lane/PHY read-only diag */
#define F_FULL_CONS	(1u << 28) /* var40/42 all-excluded combo, fe44 cons */
#define F_FULL_AGGR	(1u << 29) /* var41/43 all-excluded combo, fe44 aggr */
#define F_FE44_AFTER_COMMIT_AGGR (1u << 30) /* var44 aggr after+commit */
#define F_RES150	(1u << 31) /* var45/46 whole res commit, 47/48 zeroing */

static atomic_t g_variant = ATOMIC_INIT(0);

static unsigned int variant_features(int v)
{
	switch (v) {
	case 0:  return 0;
	case 1:  return F_8A;
	case 2:  return F_NVT_DIAG;
	case 3:  return F_NVT_DIAG | F_NVT_ARG;
	case 4:  return F_NVT_DIAG | F_NVT_USECASE;
	case 5:  return F_HIGHER;
	case 6:  return F_484;
	case 7:  return F_454;
	case 8:  return F_LTPO;
	case 9:  return F_PORCH;
	case 10: return F_ASIC3344;
	case 11: return F_OSC;
	case 12: return F_8A | F_HIGHER | F_484 | F_454 | F_LTPO |
			F_PORCH | F_OSC | F_NVT_DIAG | F_NVT_ARG |
			F_NVT_USECASE;
	case 13: return F_8A | F_HIGHER | F_484 | F_454;
	case 14: return F_8A | F_HIGHER | F_484 | F_454 |
			F_NVT_DIAG | F_NVT_ARG | F_NVT_USECASE;
	case 15: return F_TYPE9;
	case 16: return F_TYPE9_8A;
	case 17: return F_FE44;
	case 18: return F_49;
	case 19: return F_HIGHER | F_8A | F_NVT_DIAG |
			F_NVT_USECASE | F_TYPE9_8A;
	case 20: return F_FE44_AGGR;
	case 21: return F_FE44_CONS;
	case 22: return F_FE44_AFTER;
	case 23: return F_FE44_FIRST;
	case 24: return F_INIT_DUMP | F_NVT_DIAG;
	case 25: return F_FE44_AFTER_FIRST;
	case 26: return F_FE44_AFTER_DC;
	case 27: return F_8A | F_FE44_AFTER_FIRST;
	case 28: return F_COMBO28;
	case 29: return F_COMBO28 | F_NVT_DIAG | F_NVT_ARG |
			F_NVT_USECASE | F_484;
	case 30: return F_FE44_AFTER_COMMIT;
	case 31: case 32: case 33: case 34:
	case 35: case 36: case 37: case 38:
		return F_DOWN | F_NVT_DIAG |
			((v == 37 || v == 38) ? F_NVT_USECASE : 0);
	case 39: return F_DIAG39 | F_NVT_DIAG;
	case 40: return F_FULL_CONS | F_8A | F_454 | F_484 | F_LTPO |
			F_PORCH | F_OSC | F_NVT_DIAG | F_NVT_ARG |
			F_NVT_USECASE;
	case 41: return F_FULL_AGGR | F_8A | F_454 | F_484 | F_LTPO |
			F_PORCH | F_OSC | F_NVT_DIAG | F_NVT_ARG |
			F_NVT_USECASE;
	case 42: return F_FULL_CONS | F_454 | F_484 | F_LTPO |
			F_PORCH | F_OSC | F_NVT_DIAG | F_NVT_ARG |
			F_NVT_USECASE; /* =40 but 8a stays 10, no F_8A */
	case 43: return F_FULL_AGGR | F_454 | F_484 | F_LTPO |
			F_PORCH | F_OSC | F_NVT_DIAG | F_NVT_ARG |
			F_NVT_USECASE; /* =41 but 8a stays 10, no F_8A */
	case 44: return F_FE44_AFTER_COMMIT_AGGR;
	case 45: return F_RES150 | F_NVT_DIAG; /* whole res cons commit */
	case 46: return F_RES150 | F_NVT_DIAG; /* whole res aggr commit */
	case 47: return F_RES150 | F_NVT_DIAG; /* whole res cons zeroing */
	case 48: return F_RES150 | F_NVT_DIAG; /* whole res aggr zeroing */
	default: return 0;
	}
}

/* ---- module_param variant, 0644, validated + logged on write.
 * Custom ops (kstrtoint/scnprintf CRCs known from stock
 * __versions; param_ops_int CRC 0xa8d76d3d also known, but plain
 * module_param(int) cannot validate range or log the switch). */
static int variant_set(const char *val, const struct kernel_param *kp)
{
	int v, old, ret;

	ret = kstrtoint(val, 0, &v);
	if (ret || v < 0 || v > VARIANT_MAX) {
		pr_info(TAG "variant=%d FAIL param write rejected val=%s ret=%d want 0..%d\n",
			atomic_read(&g_variant), val ? val : "(null)",
			ret, VARIANT_MAX);
		return ret ? ret : -EINVAL;
	}
	old = atomic_xchg(&g_variant, v);
	pr_info(TAG "variant=%d param write: %d -> %d, takes effect on next tier switch (var31..38 switch 120 then 144, var45/46/47/48/42/43/44/39/24/20/27/40/41 switch 144 then 150)\n",
		v, old, v);
	return 0;
}

static int variant_get(char *buffer, const struct kernel_param *kp)
{
	return scnprintf(buffer, PAGE_SIZE, "%d\n", atomic_read(&g_variant));
}

static const struct kernel_param_ops variant_ops = {
	.set = variant_set,
	.get = variant_get,
};
module_param_cb(variant, &variant_ops, NULL, 0644);
MODULE_PARM_DESC(variant, "0..48 multi-variant selector, see delivery notes");

static struct kprobe kp_set_mode;
static struct kprobe kp_panel_switch;
static struct kprobe kp_dyn_clk;
static struct kprobe kp_tx;
static struct kprobe kp_osc;
static bool tx_registered, dyn_registered, ps_registered, osc_registered;
static struct kprobe kp_nvt_fps, kp_nvt_mipi;
static struct kretprobe krp_usecase, krp_mipi;
static bool nvt_fps_registered, nvt_mipi_registered, usecase_registered;
static bool mipi_ret_registered;
static atomic_t nvt_events = ATOMIC_INIT(0);
static atomic_t usecase_events = ATOMIC_INIT(0);
/* v19 FIX2: depth of mipicmd calls currently inside the force
 * window (F_NVT_USECASE + pending150 at entry). EVERY
 * get_usecase_id return while depth>0 is forced to 1; v18
 * armed only 2 and the 3rd return (0) escaped the ASIC gate.
 * Entry/return kretprobe pair keeps depth exact per call. */
static atomic_t usecase_window = ATOMIC_INIT(0);
static atomic_t usecase_forced_events = ATOMIC_INIT(0);
static atomic_t tx_events = ATOMIC_INIT(0);
static atomic_t tx107_events = ATOMIC_INIT(0);
static atomic_t tx_other_events = ATOMIC_INIT(0);
static atomic_t pending150 = ATOMIC_INIT(0);
static atomic_t ps_events = ATOMIC_INIT(0);
static atomic_t osc_events = ATOMIC_INIT(0);
static void *g_display;
static void *g_panel_saved;
static void *g_priv_saved;	/* 144 priv, shared by appended 150 */
static void *g_vivo_saved;
static atomic_t armed = ATOMIC_INIT(0);
static atomic_t events = ATOMIC_INIT(0);
static struct work_struct oc_work;
static u8 snap[MAX_MODES * MODE_SIZE];

/* higher-fps injection, prepared in work context at append time */
static void *g_orig_cmds;
static u32 g_orig_count;
static void *g_exp_cmds;	/* leaked on purpose, reboot reclaims */
static u32 g_exp_count;
static bool g_higher_ready;
static bool g_higher_active;
/* after-8a expanded type21, kinds: 0=var22 cons12 count17,
 * 1=var25/27 first-block6 count11, 2=var26 first6 71dc count11,
 * 3=var28/29 combo count14, 4=var30 cons12 count17 with block2
 * 71c0/4d3c + 7809/79cf commit kept (no zeroing),
 * 5=var44 aggr12 count17 (71dc/4cd7 + 7100/4c00 + commit) */
static void *g_after_cmds[6];
static u32 g_after_count[6];
static bool g_after_ready[6];
static int g_after_active_kind = -1;
static void *g_after_dc_tx;
static void *g_after_commit_tx[2];
static atomic_t init_dump_events = ATOMIC_INIT(0);

/* type22 slot borrowing (variants 15..21), prepared at append:
 * cloned cmd arrays sharing stock tx_bufs read-only, except
 * changed payloads (kind2 8a, kind4 49, kind5/6 extrapolated
 * fe44) which are own allocs so stock payloads never change.
 * kind: 1=type9, 2=type9+8a0f, 3=fe44 subset, 4=49 7c3e,
 * 5=fe44 extrap aggressive (var20), 6=fe44 extrap cons (var21),
 * 7=fe44 cons first block only (var23, count6, no block2). */
static void *g_t22_cmds[8];
static u32 g_t22_count[8];
static u32 g_t22_state;		/* copied from type9 (HS) */
static u32 g_t22_orig_state;
static u32 g_t22_orig_count;
static void *g_t22_orig_cmds;
static bool g_t22_ready;
static int g_t22_active_kind;

/* LTPO originals */
static const unsigned int ltpo_offs[4] = {0x458, 0x464, 0x468, 0x46c};
static u32 g_ltpo_orig[4];
static bool g_ltpo_captured;
static bool g_ltpo_applied;

static bool ptr_ok(const void *p)
{
	unsigned long v = (unsigned long)p;
	return v >= 0xffff000000000000UL && (v & 0x7UL) == 0;
}

static bool rd(const void *base, unsigned int off, void *out, size_t n)
{
	if (!ptr_ok(base))
		return false;
	return copy_from_kernel_nofault(out, (const char *)base + off, n) == 0;
}

static u32 s32at(const u8 *s, unsigned int off)
{
	u32 v; memcpy(&v, s + off, 4); return v;
}
static u64 s64at(const u8 *s, unsigned int off)
{
	u64 v; memcpy(&v, s + off, 8); return v;
}

static bool refresh_known(u32 r)
{
	return r == 60 || r == 90 || r == 120 || r == 144;
}

/* read one cmd_set header; returns false + FAIL log item on error */
static bool cmd_set_read(void *priv, unsigned int off, const char *item,
			 int variant, u32 *count, void **cmds)
{
	u32 state = 0;

	if (!ptr_ok(priv) || !rd(priv, off + 4, &state, 4) ||
	    !rd(priv, off + 8, count, 4) || !rd(priv, off + 0x10, cmds, 8)) {
		pr_info(TAG "variant=%d FAIL %s cmd_set read priv=%px off=%x\n",
			variant, item, priv, off);
		return false;
	}
	if (*count < 1 || *count > 32 || !ptr_ok(*cmds)) {
		pr_info(TAG "variant=%d FAIL %s state=%u count=%u cmds=%px want count 1..32\n",
			variant, item, state, *count, *cmds);
		return false;
	}
	return true;
}

/* payload of cmd i (first 2 bytes); tx_len must be 2 for our cmds */
static bool cmd_payload2(void *cmds, u32 i, u8 pl[2], void **tx_out)
{
	void *tx = NULL;
	u64 tl = 0;

	if (!rd((char *)cmds + i * 64, 8, &tl, 8) ||
	    !rd((char *)cmds + i * 64, 0x10, &tx, 8) ||
	    tl != 2 || !ptr_ok(tx) || !rd(tx, 0, pl, 2))
		return false;
	if (tx_out)
		*tx_out = tx;
	return true;
}

/* ---------------- ASIC (186/187) ---------------- */
static void oc_asic_fix_one(void *priv, unsigned int off, u8 stock_hi,
			    u8 stock_lo, u32 type, u32 refresh, int variant)
{
	void *cmds = NULL, *tx = NULL;
	u32 count = 0;
	u64 tx_len = 0;
	u8 payload[4] = {0, 0, 0, 0};
	u8 want_hi, want_lo;
	bool diag = (refresh == TARGET_REFRESH);
	unsigned int feat = variant_features(variant);

	if (!cmd_set_read(priv, off, "asic", variant, &count, &cmds))
		return;
	if (count != 1) {
		pr_info(TAG "variant=%d FAIL asic%u count=%u want 1\n",
			variant, type, count);
		return;
	}
	if (!rd(cmds, 8, &tx_len, 8) || !rd(cmds, 0x10, &tx, 8) ||
	    tx_len != 4 || !ptr_ok(tx) || !rd(tx, 0, payload, 4)) {
		pr_info(TAG "variant=%d FAIL asic%u tx_len=%llu tx=%px payload read\n",
			variant, type, tx_len, tx);
		return;
	}
	if (diag)
		pr_info(TAG "variant=%d asic%u diag payload=%02x %02x %02x %02x\n",
			variant, type, payload[0], payload[1],
			payload[2], payload[3]);
	if (payload[0] != 0x52 || payload[1] != 0xff) {
		pr_info(TAG "variant=%d FAIL asic%u payload head %02x %02x want 52 ff\n",
			variant, type, payload[0], payload[1]);
		return;
	}
	if (refresh == TARGET_REFRESH) {
		if (feat & F_ASIC3344) { want_hi = 0x33; want_lo = 0x44; }
		else { want_hi = 0x32; want_lo = 0xe1; }
	} else {
		want_hi = stock_hi; want_lo = stock_lo;
	}
	if (payload[2] == want_hi && payload[3] == want_lo)
		return;
	/* only ever move between known values, fail-closed */
	if (!((payload[2] == stock_hi && payload[3] == stock_lo) ||
	      (payload[2] == 0x32 && payload[3] == 0xe1) ||
	      (payload[2] == 0x33 && payload[3] == 0x44) ||
	      (payload[2] == 0x3c && payload[3] == 0x8c))) {
		pr_info(TAG "variant=%d FAIL asic%u value=%02x%02x unknown, not touching\n",
			variant, type, payload[2], payload[3]);
		return;
	}
	*(volatile u8 *)((char *)tx + 2) = want_hi;
	*(volatile u8 *)((char *)tx + 3) = want_lo;
	if (rd(tx, 0, payload, 4) && payload[2] == want_hi &&
	    payload[3] == want_lo)
		pr_info(TAG "variant=%d asic%u fix refresh=%u value -> %02x%02x\n",
			variant, type, refresh, want_hi, want_lo);
	else
		pr_info(TAG "variant=%d FAIL asic%u fix refresh=%u readback=%02x%02x want %02x%02x\n",
			variant, type, refresh, payload[2], payload[3],
			want_hi, want_lo);
}

static void oc_asic_fix(void *priv, u32 refresh, int variant)
{
	oc_asic_fix_one(priv, 0x1170, 0x3c, 0x8c, 186, refresh, variant);
	oc_asic_fix_one(priv, 0x1188, 0x34, 0xd0, 187, refresh, variant);
}

/* ---------------- timing bc/8a (cb read-only) ----------------
 * Scan type21 cmds by payload head byte, never assume index.
 * want = modified only at 150 with matching feature, else stock:
 * this is the restore path for every non-150 / mismatched switch. */
static void oc_timing_fix(void *priv, u32 refresh, int variant)
{
	static const struct {
		u8 head, stock, mod;
		unsigned int feat;
		const char *name;
	} items[2] = {
		{0xbc, 0x01, 0x00, F_BC, "bc"},
		{0x8a, 0x10, 0x0f, F_8A, "8a"},
	}; /* cb deliberately absent: v17 cb00 = green screen, never write cb */
	void *cmds = NULL;
	u32 count = 0, i;
	int k;
	unsigned int feat = variant_features(variant);
	u8 seen[2] = {0xff, 0xff};
	u8 cb_seen = 0xff;

	if (!cmd_set_read(priv, 0x1f8, "timing21", variant, &count, &cmds))
		return;
	for (i = 0; i < count; i++) {
		u8 pl[2] = {0, 0};
		void *tx = NULL;

		if (!cmd_payload2(cmds, i, pl, &tx))
			continue; /* fe98/fe00 page cmds etc, not ours */
		if (pl[0] == 0xcb)
			cb_seen = pl[1]; /* read-only diag, never written */
		for (k = 0; k < 2; k++) {
			u8 want;

			if (pl[0] != items[k].head)
				continue;
			seen[k] = pl[1];
			want = (refresh == TARGET_REFRESH &&
				(feat & items[k].feat)) ?
				items[k].mod : items[k].stock;
			if (pl[1] == want)
				continue;
			if (pl[1] != items[k].stock && pl[1] != items[k].mod) {
				pr_info(TAG "variant=%d FAIL timing %s cmd[%u] value=%02x unknown want stock %02x/mod %02x, not touching\n",
					variant, items[k].name, i, pl[1],
					items[k].stock, items[k].mod);
				continue;
			}
			*(volatile u8 *)((char *)tx + 1) = want;
			if (rd(tx, 0, pl, 2) && pl[1] == want) {
				seen[k] = want;
				pr_info(TAG "variant=%d timing %s fix refresh=%u cmd[%u] -> %02x %02x\n",
					variant, items[k].name, refresh, i,
					items[k].head, want);
			} else {
				pr_info(TAG "variant=%d FAIL timing %s fix refresh=%u cmd[%u] readback=%02x want %02x\n",
					variant, items[k].name, refresh, i,
					pl[1], want);
			}
		}
	}
	for (k = 0; k < 2; k++)
		if (seen[k] == 0xff)
			pr_info(TAG "variant=%d FAIL timing %s cmd not found in type21 count=%u (refresh=%u)\n",
				variant, items[k].name, count, refresh);
	pr_info(TAG "variant=%d timing diag refresh=%u count=%u cb=%02x(read-only) bc=%02x 8a=%02x\n",
		variant, refresh, count, cb_seen, seen[0], seen[1]);
}

/* ---------------- higher-fps injection ---------------- */
static bool oc_higher_prepare(void *priv, int variant, gfp_t gfp)
{
	void *cmds21 = NULL, *cmds130 = NULL;
	u32 count21 = 0, count130 = 0, i, idx8a = 0xffffffff;
	u8 hi_struct[3][64];
	int triple = -1;

	if (g_higher_ready)
		return true;
	if (!cmd_set_read(priv, 0x1f8, "higher-prep type21", variant,
			  &count21, &cmds21))
		return false;
	if (!cmd_set_read(priv, 0xc30, "higher-prep type130", variant,
			  &count130, &cmds130))
		return false;
	pr_info(TAG "variant=%d higher-prep diag type21 count=%u type130 count=%u cmds130=%px (stock higher is fe40/75f2/fe00 count3; v18 inserted only fe40/75f2 and 8a landed on fe40 page, v19 inserts whole triple)\n",
		variant, count21, count130, cmds130);
	if (count130 < 3 || count130 > 8) {
		pr_info(TAG "variant=%d FAIL higher-prep type130 count=%u want 3..8 containing fe40/75f2/fe00 triple, injection disabled\n",
			variant, count130);
		return false;
	}
	for (i = 0; i < count130; i++) {
		u8 pl[2] = {0, 0};
		u64 tl130 = 0;

		rd((char *)cmds130 + i * 64, 8, &tl130, 8);
		if (!cmd_payload2(cmds130, i, pl, NULL)) {
			pr_info(TAG "variant=%d higher-prep type130 cmd[%u] skip tx_len=%llu (not a 2B payload cmd)\n",
				variant, i, tl130);
			continue;
		}
		pr_info(TAG "variant=%d higher-prep type130 cmd[%u] tx_len=%llu payload=%02x %02x\n",
			variant, i, tl130, pl[0], pl[1]);
		if (pl[0] == 0xfe && pl[1] == 0x40 && i + 2 < count130) {
			u8 p1[2] = {0, 0}, p2[2] = {0, 0};

			if (cmd_payload2(cmds130, i + 1, p1, NULL) &&
			    cmd_payload2(cmds130, i + 2, p2, NULL) &&
			    p1[0] == 0x75 && p1[1] == 0xf2 &&
			    p2[0] == 0xfe && p2[1] == 0x00)
				triple = (int)i;
		}
	}
	if (triple < 0) {
		pr_info(TAG "variant=%d FAIL higher-prep no consecutive fe40/75f2/fe00 triple in type130, injection disabled (fe00 page restore missing would put 8a on wrong page)\n",
			variant);
		return false;
	}
	for (i = 0; i < 3; i++)
		if (!rd((char *)cmds130 + (triple + i) * 64, 0,
			hi_struct[i], 64))
			return false;
	for (i = 0; i < count21; i++) {
		u8 pl[2] = {0, 0};

		if (cmd_payload2(cmds21, i, pl, NULL)) {
			pr_info(TAG "variant=%d higher-prep type21 cmd[%u] payload=%02x %02x\n",
				variant, i, pl[0], pl[1]);
			if (pl[0] == 0x8a)
				idx8a = i;
		}
	}
	if (idx8a == 0xffffffff) {
		pr_info(TAG "variant=%d FAIL higher-prep no 8a cmd in type21, injection disabled\n",
			variant);
		return false;
	}
	g_exp_cmds = kmalloc((count21 + 3) * 64, gfp);
	if (!g_exp_cmds) {
		pr_info(TAG "variant=%d FAIL higher-prep alloc expanded cmds\n",
			variant);
		return false;
	}
	if (copy_from_kernel_nofault(g_exp_cmds, cmds21, idx8a * 64) ||
	    copy_from_kernel_nofault((char *)g_exp_cmds + (idx8a + 3) * 64,
				     (char *)cmds21 + idx8a * 64,
				     (count21 - idx8a) * 64)) {
		pr_info(TAG "variant=%d FAIL higher-prep copy orig cmds\n",
			variant);
		kfree(g_exp_cmds);
		g_exp_cmds = NULL;
		return false;
	}
	for (i = 0; i < 3; i++)
		memcpy((char *)g_exp_cmds + (idx8a + i) * 64,
		       hi_struct[i], 64);
	g_orig_cmds = cmds21;
	g_orig_count = count21;
	g_exp_count = count21 + 3;
	g_higher_ready = true;
	pr_info(TAG "variant=%d higher-prep PASS orig count=%u expanded count=%u insert fe40/75f2/fe00 before 8a cmd[%u], 8a back on fe00 page, tx_buf shared read-only\n",
		variant, count21, g_exp_count, idx8a);
	return true;
}

static void oc_higher_restore(int variant, u32 refresh)
{
	void *cur_cmds = NULL;
	u32 cur_count = 0;

	if (!g_higher_active)
		return;
	if (!ptr_ok(g_priv_saved) ||
	    !rd(g_priv_saved, 0x1f8 + 8, &cur_count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur_cmds, 8)) {
		pr_info(TAG "variant=%d FAIL higher restore cmd_set read refresh=%u\n",
			variant, refresh);
		return;
	}
	if (cur_cmds != g_exp_cmds || cur_count != g_exp_count) {
		pr_info(TAG "variant=%d FAIL higher restore cur cmds=%px count=%u want expanded %px/%u, not touching\n",
			variant, cur_cmds, cur_count, g_exp_cmds, g_exp_count);
		g_higher_active = false;
		return;
	}
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) = g_orig_count;
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) = g_orig_cmds;
	g_higher_active = false;
	pr_info(TAG "variant=%d higher restore refresh=%u type21 cmds -> orig count=%u\n",
		variant, refresh, g_orig_count);
}

static void oc_higher_apply(int variant, u32 refresh)
{
	void *cur_cmds = NULL;
	u32 cur_count = 0;

	if (g_higher_active)
		return;
	if (!g_higher_ready) {
		pr_info(TAG "variant=%d FAIL higher apply refresh=%u not prepared (see higher-prep FAIL lines above), timing stock sent\n",
			variant, refresh);
		return;
	}
	if (!rd(g_priv_saved, 0x1f8 + 8, &cur_count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur_cmds, 8) ||
	    cur_cmds != g_orig_cmds || cur_count != g_orig_count) {
		pr_info(TAG "variant=%d FAIL higher apply cur cmds=%px count=%u want orig %px/%u, not touching\n",
			variant, cur_cmds, cur_count, g_orig_cmds, g_orig_count);
		return;
	}
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) = g_exp_cmds;
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) = g_exp_count;
	g_higher_active = true;
	pr_info(TAG "variant=%d higher apply refresh=%u type21 cmds -> expanded count=%u (fe40/75f2/fe00 before 8a, fe00 page)\n",
		variant, refresh, g_exp_count);
}



/* ---------------- fe44 AFTER 8a inside type21 ----------------
 * v21 log (vivo-oc_0_20ua.txt): var22 truly emitted count17
 * fe98 cb01 fe00 bc01 8a10 fe44 71c0 4d3c 7800 7900 fe00
 * fe44 7100 4d00 7809 79cf fe00 in one type21 tx, still 144.
 * var23 truly emitted type22 count6 first-block only, but BEFORE
 * panel_switch/type21 (46682.041767 type22 < 46682.044597
 * type21), still 144. Missing cell of the 2x2 (order x block2):
 * after-8a + first-block-only. Kinds:
 * 0 var22 cons12 after 8a count17 (with block2 zeroing)
 * 1 var25 cons first6 after 8a count11 (no block2); var27
 *   reuses kind1 plus F_8A (timing fix sets shared 8a tx_buf
 *   to 0f before apply, restores 10 on non-150)
 * 2 var26 first6 after 8a count11 with 71 dc (own tx_buf,
 *   4d addr/value stay 4d3c; only 71 steps c0->dc)
 * 4 var30 cons12 after 8a count17, block2 7100/4d00 rewritten
 *   to 71c0/4d3c (own tx_bufs), 7809/79cf commit kept;
 *   single-variable vs kind0/var22
 * 5 var44 aggr12 after 8a count17: fe98 cb01 fe00 bc01 8a10
 *   fe44 71dc 4cd7 7800 7900 fe00 fe44 7100 4c00 7809 79cf
 *   fe00 (src = type22 kind5 aggr subset, own tx_bufs there)
 * Fail-closed: type21 exact stock 5 (cb01 read-only) and the
 * source fe44 seq prepared + payload readback verified. */
static int oc_after_kind(unsigned int feat)
{
	if (feat & F_FE44_AFTER)
		return 0;
	if (feat & F_FE44_AFTER_FIRST)
		return 1;
	if (feat & F_FE44_AFTER_DC)
		return 2;
	if (feat & F_COMBO28)
		return 3;
	if (feat & F_FE44_AFTER_COMMIT)
		return 4;
	if (feat & F_FE44_AFTER_COMMIT_AGGR)
		return 5;
	return -1;
}

static bool oc_after_prepare_one(void *priv, int variant, gfp_t gfp,
				 int kind)
{
	static const u8 want21[5][2] = {
		{0xfe,0x98},{0xcb,0x01},{0xfe,0x00},{0xbc,0x01},
		{0x8a,0x10},
	};
	void *cmds21 = NULL, *src = NULL;
	u32 count21 = 0, src_count = 0, total, i;
	u8 want71 = (kind == 2 || kind == 5) ? 0xdc : 0xc0;
	u8 want4a = kind == 5 ? 0x4c : 0x4d;
	u8 want4v = kind == 5 ? 0xd7 : 0x3c;
	u8 pl[2] = {0, 0};

	if (g_after_ready[kind])
		return true;
	if (kind == 0 || kind == 4) {
		src = g_t22_cmds[6];
		src_count = 12;
	} else if (kind == 5) {
		src = g_t22_cmds[5]; /* aggr fe44 subset count12 */
		src_count = 12;
	} else {
		src = g_t22_cmds[7];
		src_count = 6;
	}
	if (!g_t22_ready || !src || g_t22_count[kind == 5 ? 5 : (kind == 0 || kind == 4) ? 6 : 7] != src_count) {
		pr_info(TAG "variant=%d FAIL after-prep kind=%d fe44 seq not prepared (type22-prep first), injection disabled\n",
			variant, kind);
		return false;
	}
	if (!cmd_set_read(priv, 0x1f8, "after-prep type21", variant,
			  &count21, &cmds21))
		return false;
	if (count21 != 5) {
		pr_info(TAG "variant=%d FAIL after-prep kind=%d type21 count=%u want stock 5, injection disabled\n",
			variant, kind, count21);
		return false;
	}
	for (i = 0; i < 5; i++) {
		/* cmd[4] 8a may be 0f residue from a prior 8a variant
		 * (shared tx_buf; timing_fix owns 10/0f at send time) */
		if (!cmd_payload2(cmds21, i, pl, NULL) ||
		    pl[0] != want21[i][0] ||
		    (pl[1] != want21[i][1] &&
		     !(i == 4 && pl[0] == 0x8a && pl[1] == 0x0f))) {
			pr_info(TAG "variant=%d FAIL after-prep kind=%d type21 cmd[%u] payload=%02x %02x want %02x %02x, injection disabled\n",
				variant, kind, i, pl[0], pl[1],
				want21[i][0], want21[i][1]);
			return false;
		}
	}
	total = kind == 3 ? 14 : 5 + src_count;
	g_after_cmds[kind] = kmalloc(total * 64, gfp);
	if (!g_after_cmds[kind]) {
		pr_info(TAG "variant=%d FAIL after-prep kind=%d alloc expanded cmds\n",
			variant, kind);
		return false;
	}
	if (kind == 3) {
		/* v23 combo: stock4 + higher triple (type130) + 8a +
		 * fe44 first6, one tx count14, no block2. Fixes
		 * higher/after mutual exclusion (both expanded type21
		 * and second apply FAILed on non-orig cmds). */
		void *cmds130 = NULL;
		u32 count130 = 0, hi = 0;
		bool found = false;

		if (!cmd_set_read(priv, 0xc30, "combo28 type130", variant,
				  &count130, &cmds130) ||
		    count130 < 3 || count130 > 8) {
			pr_info(TAG "variant=%d FAIL combo28 type130 count=%u want 3..8\n",
				variant, count130);
			goto fail;
		}
		for (hi = 0; hi + 2 < count130; hi++) {
			u8 a[2], b[2], c[2];
			if (cmd_payload2(cmds130, hi, a, NULL) &&
			    cmd_payload2(cmds130, hi + 1, b, NULL) &&
			    cmd_payload2(cmds130, hi + 2, c, NULL) &&
			    a[0] == 0xfe && a[1] == 0x40 &&
			    b[0] == 0x75 && b[1] == 0xf2 &&
			    c[0] == 0xfe && c[1] == 0x00) {
				found = true;
				break;
			}
		}
		if (!found) {
			pr_info(TAG "variant=%d FAIL combo28 no fe40/75f2/fe00 triple in type130\n",
				variant);
			goto fail;
		}
		if (copy_from_kernel_nofault(g_after_cmds[kind], cmds21,
					     4 * 64) ||
		    copy_from_kernel_nofault((char *)g_after_cmds[kind] +
					     4 * 64,
					     (char *)cmds130 + hi * 64,
					     3 * 64) ||
		    copy_from_kernel_nofault((char *)g_after_cmds[kind] +
					     7 * 64,
					     (char *)cmds21 + 4 * 64, 64) ||
		    copy_from_kernel_nofault((char *)g_after_cmds[kind] +
					     8 * 64, src, 6 * 64)) {
			pr_info(TAG "variant=%d FAIL combo28 copy cmds\n",
				variant);
			goto fail;
		}
	} else if (copy_from_kernel_nofault(g_after_cmds[kind], cmds21, 5 * 64) ||
	    copy_from_kernel_nofault((char *)g_after_cmds[kind] + 5 * 64,
				     src, src_count * 64)) {
		pr_info(TAG "variant=%d FAIL after-prep kind=%d copy cmds\n",
			variant, kind);
		goto fail;
	}
	if (kind == 2) {
		/* own tx_buf for 71dc so kind1/23 71c0 stays intact */
		g_after_dc_tx = kmalloc(2, gfp);
		if (!g_after_dc_tx) {
			pr_info(TAG "variant=%d FAIL after-prep kind=2 alloc dc tx_buf\n",
				variant);
			goto fail;
		}
		((u8 *)g_after_dc_tx)[0] = 0x71;
		((u8 *)g_after_dc_tx)[1] = 0xdc;
		*(void **)((char *)g_after_cmds[kind] + 6 * 64 + 0x10) =
			g_after_dc_tx;
	}
	if (kind == 4) {
		/* own tx_bufs for block2 cmd[12]=71c0 cmd[13]=4d3c
		 * so kind0/var22 7100/4d00 and stock stay intact;
		 * cmd[14]=7809 cmd[15]=79cf commit pair kept. */
		static const u8 commit[2][2] = {
			{0x71, 0xc0}, {0x4d, 0x3c}};
		u32 j;

		for (j = 0; j < 2; j++) {
			g_after_commit_tx[j] = kmalloc(2, gfp);
			if (!g_after_commit_tx[j]) {
				pr_info(TAG "variant=%d FAIL after-prep kind=4 alloc commit tx_buf\n",
					variant);
				goto fail;
			}
			((u8 *)g_after_commit_tx[j])[0] = commit[j][0];
			((u8 *)g_after_commit_tx[j])[1] = commit[j][1];
			*(void **)((char *)g_after_cmds[kind] +
				   (12 + j) * 64 + 0x10) =
				g_after_commit_tx[j];
		}
	}
	/* verify: cmd[5]=fe44 cmd[6]=71<want> cmd[7]=4d3c tail=fe00,
	 * and no block2 zeroing (7100/4d00) in kinds 1/2 */
	if (!cmd_payload2(g_after_cmds[kind], kind == 3 ? 8 : 5, pl, NULL) ||
	    pl[0] != 0xfe || pl[1] != 0x44 ||
	    !cmd_payload2(g_after_cmds[kind], kind == 3 ? 9 : 6, pl, NULL) ||
	    pl[0] != 0x71 || pl[1] != want71 ||
	    !cmd_payload2(g_after_cmds[kind], kind == 3 ? 10 : 7, pl, NULL) ||
	    pl[0] != want4a || pl[1] != want4v ||
	    !cmd_payload2(g_after_cmds[kind], total - 1, pl, NULL) ||
	    pl[0] != 0xfe || pl[1] != 0x00) {
		pr_info(TAG "variant=%d FAIL after-prep kind=%d verify payload=%02x %02x want71=%02x, injection disabled\n",
			variant, kind, pl[0], pl[1], want71);
		goto fail;
	}
	if (kind != 0 && kind != 5) { /* kind5 block2 7100/4c00 is spec */
		for (i = kind == 3 ? 8 : 5; i < total; i++) {
			if (cmd_payload2(g_after_cmds[kind], i, pl, NULL) &&
			    ((pl[0] == 0x71 && pl[1] == 0x00) ||
			     (pl[0] == 0x4d && pl[1] == 0x00))) {
				pr_info(TAG "variant=%d FAIL after-prep kind=%d block2 zeroing at cmd[%u] %02x %02x, injection disabled\n",
					variant, kind, i, pl[0], pl[1]);
				goto fail;
			}
		}
	}
	if (kind == 4 || kind == 5) {
		/* full 17-cmd readback, cb01 stock read-only; cmd[4]
		 * 8a shared tx may read 10 or 0f residue at prep time,
		 * timing_fix sets the variant want (44: 10) at send */
		static const u8 want30[17][2] = {
			{0xfe,0x98},{0xcb,0x01},{0xfe,0x00},
			{0xbc,0x01},{0x8a,0x10},{0xfe,0x44},
			{0x71,0xc0},{0x4d,0x3c},{0x78,0x00},
			{0x79,0x00},{0xfe,0x00},{0xfe,0x44},
			{0x71,0xc0},{0x4d,0x3c},{0x78,0x09},
			{0x79,0xcf},{0xfe,0x00},
		};
		static const u8 want44[17][2] = {
			{0xfe,0x98},{0xcb,0x01},{0xfe,0x00},
			{0xbc,0x01},{0x8a,0x10},{0xfe,0x44},
			{0x71,0xdc},{0x4c,0xd7},{0x78,0x00},
			{0x79,0x00},{0xfe,0x00},{0xfe,0x44},
			{0x71,0x00},{0x4c,0x00},{0x78,0x09},
			{0x79,0xcf},{0xfe,0x00},
		};
		const u8 (*want)[2] = kind == 5 ? want44 : want30;

		if (total != 17) {
			pr_info(TAG "variant=%d FAIL after-prep kind=%d total=%u want 17, injection disabled\n",
				variant, kind, total);
			goto fail;
		}
		for (i = 0; i < 17; i++) {
			if (!cmd_payload2(g_after_cmds[kind], i,
					  pl, NULL) ||
			    pl[0] != want[i][0] ||
			    (pl[1] != want[i][1] &&
			     !(i == 4 && pl[0] == 0x8a && pl[1] == 0x0f))) {
				pr_info(TAG "variant=%d FAIL after-prep kind=%d cmd[%u] payload=%02x %02x want %02x %02x, injection disabled\n",
					variant, kind, i, pl[0], pl[1],
					want[i][0], want[i][1]);
				goto fail;
			}
			pr_info(TAG "variant=%d after-prep kind=%d cmd[%u] payload=%02x %02x\n",
				variant, kind, i, pl[0], pl[1]);
		}
	}
	if (!g_orig_cmds) {
		g_orig_cmds = cmds21;
		g_orig_count = count21;
	}
	g_after_count[kind] = total;
	g_after_ready[kind] = true;
	pr_info(TAG "variant=%d after-prep PASS kind=%d type21 count5 -> expanded%u fe44 after 8a (fe98 cb01 fe00 bc01 8a10 fe44 71%02x %02x%02x 7800 7900 fe00%s), cb read-only\n",
		variant, kind, total, want71, want4a, want4v,
		kind == 0 ? " fe44 7100 4d00 7809 79cf fe00" :
		kind == 4 ? " fe44 71c0 4d3c 7809 79cf fe00 COMMIT" :
		kind == 5 ? " fe44 7100 4c00 7809 79cf fe00 COMMIT-AGGR var44" :
		" NO block2");
	return true;
fail:
	kfree(g_after_cmds[kind]);
	g_after_cmds[kind] = NULL;
	if (kind == 2 && g_after_dc_tx) {
		kfree(g_after_dc_tx);
		g_after_dc_tx = NULL;
	}
	if (kind == 4) {
		kfree(g_after_commit_tx[0]);
		kfree(g_after_commit_tx[1]);
		g_after_commit_tx[0] = NULL;
		g_after_commit_tx[1] = NULL;
	}
	return false;
}

static bool oc_after_prepare(void *priv, int variant, gfp_t gfp)
{
	bool ok = true;
	int kind;

	for (kind = 0; kind < 6; kind++)
		if (!oc_after_prepare_one(priv, variant, gfp, kind))
			ok = false;
	return ok;
}

static void oc_after_restore(int variant, u32 refresh)
{
	void *cur_cmds = NULL;
	u32 cur_count = 0;
	int kind = g_after_active_kind;

	if (kind < 0)
		return;
	if (!ptr_ok(g_priv_saved) ||
	    !rd(g_priv_saved, 0x1f8 + 8, &cur_count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur_cmds, 8)) {
		pr_info(TAG "variant=%d FAIL after restore kind=%d cmd_set read refresh=%u\n",
			variant, kind, refresh);
		return;
	}
	if (cur_cmds != g_after_cmds[kind] ||
	    cur_count != g_after_count[kind]) {
		pr_info(TAG "variant=%d FAIL after restore kind=%d cur cmds=%px count=%u want expanded %px/%u, not touching\n",
			variant, kind, cur_cmds, cur_count,
			g_after_cmds[kind], g_after_count[kind]);
		g_after_active_kind = -1;
		return;
	}
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) = g_orig_count;
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_orig_cmds;
	g_after_active_kind = -1;
	pr_info(TAG "variant=%d after restore kind=%d refresh=%u type21 cmds -> orig count=%u\n",
		variant, kind, refresh, g_orig_count);
}

static void oc_after_apply(int variant, u32 refresh, int kind)
{
	void *cur_cmds = NULL;
	u32 cur_count = 0;

	if (kind < 0 || g_after_active_kind == kind)
		return;
	if (g_after_active_kind >= 0)
		oc_after_restore(variant, refresh);
	if (!g_after_ready[kind]) {
		pr_info(TAG "variant=%d FAIL after apply kind=%d refresh=%u not prepared (see after-prep FAIL lines), timing stock sent\n",
			variant, kind, refresh);
		return;
	}
	if (!rd(g_priv_saved, 0x1f8 + 8, &cur_count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur_cmds, 8) ||
	    cur_cmds != g_orig_cmds || cur_count != g_orig_count) {
		pr_info(TAG "variant=%d FAIL after apply kind=%d cur cmds=%px count=%u want orig %px/%u, not touching\n",
			variant, kind, cur_cmds, cur_count,
			g_orig_cmds, g_orig_count);
		return;
	}
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_after_cmds[kind];
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) =
		g_after_count[kind];
	g_after_active_kind = kind;
	pr_info(TAG "variant=%d after apply kind=%d refresh=%u type21 cmds -> expanded count=%u (fe44 AFTER 8a in same tx, type22 empty)\n",
		variant, kind, refresh, g_after_count[kind]);
	{ u32 i; u8 pl[2] = {0, 0};
	  for (i = 0; i < g_after_count[kind]; i++)
		if (cmd_payload2(g_after_cmds[kind], i, pl, NULL))
			pr_info(TAG "variant=%d after apply kind=%d cmd[%u] payload=%02x %02x\n",
				variant, kind, i, pl[0], pl[1]);
	}
}

/* ---------------- variant24 init/OSC diagnostic dump ----------------
 * No writes. dtbo on-command identical across tiers except tail,
 * so no OSC candidate with evidence; dump live priv table to
 * find init cmd_set (largest count) and its fe-page layout. */
static void oc_init_dump(void *priv, int variant)
{
	u32 type, best_type = 0, best_count = 0;
	void *best_cmds = NULL;

	if (atomic_inc_return(&init_dump_events) > 4) {
		pr_info(TAG "variant=%d init-dump diag cap reached, skipped\n",
			variant);
		return;
	}
	pr_info(TAG "variant=%d init-dump begin priv=%px types 0..191 (non-empty only, read-only)\n",
		variant, priv);
	for (type = 0; type < 192; type++) {
		u32 state = 0, count = 0, i;
		void *cmds = NULL;

		if (!rd(priv, type * 24 + 4, &state, 4) ||
		    !rd(priv, type * 24 + 8, &count, 4) ||
		    !rd(priv, type * 24 + 0x10, &cmds, 8))
			continue;
		if (!count)
			continue;
		pr_info(TAG "variant=%d init-dump type=%u state=%u count=%u cmds=%px\n",
			variant, type, state, count, cmds);
		if (count > best_count && count <= 2000 && ptr_ok(cmds)) {
			best_count = count;
			best_type = type;
			best_cmds = cmds;
		}
		if (ptr_ok(cmds) && count <= 32) {
			for (i = 0; i < count; i++) {
				u8 pl[4] = {0};
				void *tx = NULL;
				u64 tl = 0;
				size_t rn;

				rd((char *)cmds + i * 64, 8, &tl, 8);
				rd((char *)cmds + i * 64, 0x10, &tx, 8);
				rn = tl < 4 ? (size_t)tl : 4;
				if (ptr_ok(tx) && rn)
					rd(tx, 0, pl, rn);
				pr_info(TAG "variant=%d init-dump type=%u cmd[%u] tx_len=%llu payload=%02x %02x %02x %02x\n",
					variant, type, i, tl,
					pl[0], pl[1], pl[2], pl[3]);
			}
		}
	}
	pr_info(TAG "variant=%d init-dump largest type=%u count=%u cmds=%px (init candidate), fe-page transitions + first16 follow\n",
		variant, best_type, best_count, best_cmds);
	if (ptr_ok(best_cmds)) {
		u32 i;

		for (i = 0; i < best_count; i++) {
			u8 pl[4] = {0};
			void *tx = NULL;
			u64 tl = 0;
			size_t rn;

			rd((char *)best_cmds + i * 64, 8, &tl, 8);
			rd((char *)best_cmds + i * 64, 0x10, &tx, 8);
			rn = tl < 4 ? (size_t)tl : 4;
			if (ptr_ok(tx) && rn)
				rd(tx, 0, pl, rn);
			if (i < 16 || (pl[0] == 0xfe && tl >= 2))
				pr_info(TAG "variant=%d init-dump largest cmd[%u] tx_len=%llu payload=%02x %02x %02x %02x\n",
					variant, i, tl,
					pl[0], pl[1], pl[2], pl[3]);
		}
	}
	if (ptr_ok(g_vivo_saved)) {
		u32 off;

		for (off = 0x400; off < 0x4c0; off += 16) {
			u32 a = 0, b = 0, c = 0, d = 0;

			rd(g_vivo_saved, off, &a, 4);
			rd(g_vivo_saved, off + 4, &b, 4);
			rd(g_vivo_saved, off + 8, &c, 4);
			rd(g_vivo_saved, off + 12, &d, 4);
			pr_info(TAG "variant=%d init-dump vivo+%03x %u %u %u %u\n",
				variant, off, a, b, c, d);
		}
	}
	pr_info(TAG "variant=%d init-dump end (OSC candidate needs a page differing by tier or a freq-like reg; stock init had none)\n",
		variant);
}

/* ---------------- type22 slot borrowing (type9 family) ----------------
 * dsi_panel_post_switch always sends type22 (priv+0x210); stock
 * slot is empty (count0) on this panel, so filling it at 150
 * makes post_switch send our sequence after panel_switch, and
 * restoring the empty header on non-150 sends nothing again.
 * Source cmds are the stock type9 (res-switch, priv+0xd8) 144Hz
 * sequence, validated byte-for-byte before cloning; cb01 is
 * only read for validation, never written (cb00 = green, v17).
 * Fail-closed: type22 not empty, type9 count/sequence/delay
 * mismatch, or unknown header at apply/restore = no touch. */
static const u8 type9_seq[21][2] = {
	{0xfe,0x98},{0xcb,0x01},{0xfe,0x00},{0xbc,0x01},
	{0xfe,0x44},{0x71,0x80},{0x4d,0x3f},{0x78,0x00},
	{0x79,0x00},{0xfe,0x00},{0x8a,0x10},{0x02,0x00},
	{0xf1,0xa3},{0xfe,0x44},{0x71,0x00},{0x4d,0x00},
	{0x78,0x09},{0x79,0xcf},{0xfe,0x00},{0x8a,0x10},
	{0xfb,0xaa},
};

static int oc_type22_kind(unsigned int feat)
{
	if (feat & F_TYPE9_8A) return 2;
	if (feat & F_TYPE9) return 1;
	if (feat & F_FE44) return 3;
	if (feat & F_49) return 4;
	if (feat & F_FE44_AGGR) return 5;
	if (feat & F_FE44_CONS) return 6;
	if (feat & F_FE44_FIRST) return 7;
	return 0;
}

static const char *oc_type22_name(int kind)
{
	switch (kind) {
	case 1: return "type9-whole";
	case 2: return "type9+8a0f-both";
	case 3: return "fe44-subset";
	case 4: return "49-7c3e";
	case 5: return "fe44-extrap-aggr-71dc-4cd7";
	case 6: return "fe44-extrap-cons-71c0-4d3c";
	case 7: return "fe44-cons-first-block-only-71c0-4d3c";
	default: return "none";
	}
}

/* clone cmd structs at indices[] from src cmds into fresh array */
static void *oc_clone_cmds(void *src, const u8 *indices, u32 n,
			   gfp_t gfp, int variant, const char *item)
{
	void *dst = kmalloc(n * 64, gfp);
	u32 i;

	if (!dst) {
		pr_info(TAG "variant=%d FAIL type22-prep %s alloc %u cmds\n",
			variant, item, n);
		return NULL;
	}
	for (i = 0; i < n; i++) {
		if (copy_from_kernel_nofault((char *)dst + i * 64,
					     (char *)src + indices[i] * 64,
					     64)) {
			pr_info(TAG "variant=%d FAIL type22-prep %s copy cmd src[%u]\n",
				variant, item, indices[i]);
			kfree(dst);
			return NULL;
		}
	}
	return dst;
}

static bool oc_type22_prepare(void *priv, int variant, gfp_t gfp)
{
	static const u8 idx_all[21] = {0,1,2,3,4,5,6,7,8,9,10,11,12,
				       13,14,15,16,17,18,19,20};
	static const u8 idx_fe44[12] = {4,5,6,7,8,9,13,14,15,16,17,18};
	static const u8 idx_49[3] = {4,5,9};
	static const u8 idx_fe44_first[6] = {4,5,6,7,8,9};
	void *cmds9 = NULL, *cmds22 = NULL;
	u32 state9 = 0, count9 = 0, state22 = 0, count22 = 0, i;
	u32 delay_last = 0;
	void *allocs[8] = {0};
	void *tx_alloc[10] = {0};

	if (g_t22_ready)
		return true;
	if (!ptr_ok(priv) ||
	    !rd(priv, 0xd8 + 4, &state9, 4) ||
	    !rd(priv, 0xd8 + 8, &count9, 4) ||
	    !rd(priv, 0xd8 + 0x10, &cmds9, 8) ||
	    !rd(priv, 0x210 + 4, &state22, 4) ||
	    !rd(priv, 0x210 + 8, &count22, 4) ||
	    !rd(priv, 0x210 + 0x10, &cmds22, 8)) {
		pr_info(TAG "variant=%d FAIL type22-prep header read priv=%px\n",
			variant, priv);
		return false;
	}
	pr_info(TAG "variant=%d type22-prep diag type9 state=%u count=%u cmds=%px type22 state=%u count=%u cmds=%px (want type9 count21, type22 empty count0)\n",
		variant, state9, count9, cmds9, state22, count22, cmds22);
	if (count22 != 0) {
		pr_info(TAG "variant=%d FAIL type22-prep type22 slot not empty count=%u cmds=%px, not borrowing (would clobber stock post-switch cmds)\n",
			variant, count22, cmds22);
		return false;
	}
	if (count9 != 21 || !ptr_ok(cmds9)) {
		pr_info(TAG "variant=%d FAIL type22-prep type9 count=%u cmds=%px want count21, injection disabled\n",
			variant, count9, cmds9);
		return false;
	}
	for (i = 0; i < 21; i++) {
		u8 pl[2] = {0, 0};

		if (!cmd_payload2(cmds9, i, pl, NULL) ||
		    pl[0] != type9_seq[i][0] || pl[1] != type9_seq[i][1]) {
			pr_info(TAG "variant=%d FAIL type22-prep type9 cmd[%u] payload=%02x %02x want %02x %02x (144 res-switch seq), injection disabled\n",
				variant, i, pl[0], pl[1],
				type9_seq[i][0], type9_seq[i][1]);
			return false;
		}
	}
	rd((char *)cmds9 + 20 * 64, 0x2c, &delay_last, 4);
	if (delay_last != 15) {
		pr_info(TAG "variant=%d FAIL type22-prep type9 last cmd fbaa delay=%u want 15, injection disabled\n",
			variant, delay_last);
		return false;
	}
	pr_info(TAG "variant=%d type22-prep type9 seq PASS 21 cmds cb=01(read-only) 8a=10/10 fbaa delay15\n",
		variant);
	allocs[1] = oc_clone_cmds(cmds9, idx_all, 21, gfp, variant,
				  "type9-whole");
	allocs[2] = oc_clone_cmds(cmds9, idx_all, 21, gfp, variant,
				  "type9+8a0f");
	allocs[3] = oc_clone_cmds(cmds9, idx_fe44, 12, gfp, variant,
				  "fe44-subset");
	allocs[4] = oc_clone_cmds(cmds9, idx_49, 3, gfp, variant,
				  "49-7c3e");
	allocs[5] = oc_clone_cmds(cmds9, idx_fe44, 12, gfp, variant,
				  "fe44-extrap-aggr");
	allocs[6] = oc_clone_cmds(cmds9, idx_fe44, 12, gfp, variant,
				  "fe44-extrap-cons");
	allocs[7] = oc_clone_cmds(cmds9, idx_fe44_first, 6, gfp,
				  variant, "fe44-cons-first");
	if (!allocs[1] || !allocs[2] || !allocs[3] || !allocs[4] ||
	    !allocs[5] || !allocs[6] || !allocs[7])
		goto fail_free;
	/* kind2: own 8a payloads 8a0f at cmd10/cmd19, stock untouched */
	for (i = 0; i < 2; i++) {
		u32 at = i ? 19 : 10;
		u8 *tx = kmalloc(2, gfp);

		if (!tx)
			goto fail_free;
		tx_alloc[i] = tx;
		tx[0] = 0x8a; tx[1] = 0x0f;
		*(void **)((char *)allocs[2] + at * 64 + 0x10) = tx;
	}
	/* kind4: middle cmd payload 49 7c3e (3B, from 120Hz fe44 page) */
	{
		u8 *tx = kmalloc(3, gfp);

		if (!tx)
			goto fail_free;
		tx_alloc[2] = tx;
		tx[0] = 0x49; tx[1] = 0x7c; tx[2] = 0x3e;
		*(u64 *)((char *)allocs[4] + 1 * 64 + 8) = 3;
		*(void **)((char *)allocs[4] + 1 * 64 + 0x10) = tx;
		*(u32 *)((char *)allocs[4] + 1 * 64 + 0x2c) = 0;
	}
	/* kind5/6 extrapolated fe44: own tx_buf for every changed
	 * cmd, stock payloads untouched. Subset layout: [0]fe44
	 * [1]71xx [2]4x xx [3]7800 [4]7900 [5]fe00 [6]fe44
	 * [7]7100 [8]4x00 [9]7809 [10]79cf [11]fe00. Aggressive
	 * changes [1]=71dc [2]=4cd7 [8]=4c00 (block2 addr follows
	 * block1 as in every stock tier); conservative changes
	 * [1]=71c0 [2]=4d3c only, block2 stays stock-shared. */
	{
		static const u8 aggr[3][2] = {
			{0x71, 0xdc}, {0x4c, 0xd7}, {0x4c, 0x00}};
		static const u8 cons[2][2] = {
			{0x71, 0xc0}, {0x4d, 0x3c}};
		static const u8 aggr_at[3] = {1, 2, 8};
		static const u8 cons_at[2] = {1, 2};
		u32 j;

		for (j = 0; j < 3; j++) {
			u8 *tx = kmalloc(2, gfp);

			if (!tx)
				goto fail_free;
			tx_alloc[3 + j] = tx;
			tx[0] = aggr[j][0]; tx[1] = aggr[j][1];
			*(void **)((char *)allocs[5] +
				   aggr_at[j] * 64 + 0x10) = tx;
		}
		for (j = 0; j < 2; j++) {
			u8 *tx = kmalloc(2, gfp);

			if (!tx)
				goto fail_free;
			tx_alloc[6 + j] = tx;
			tx[0] = cons[j][0]; tx[1] = cons[j][1];
			*(void **)((char *)allocs[6] +
				   cons_at[j] * 64 + 0x10) = tx;
		}
		/* kind7 first-block-only: own 71c0/4d3c at [1]/[2] */
		for (j = 0; j < 2; j++) {
			u8 *tx = kmalloc(2, gfp);

			if (!tx)
				goto fail_free;
			tx_alloc[8 + j] = tx;
			tx[0] = cons[j][0]; tx[1] = cons[j][1];
			*(void **)((char *)allocs[7] +
				   cons_at[j] * 64 + 0x10) = tx;
		}
		/* readback verify own payloads before publishing */
		for (j = 0; j < 3; j++) {
			u8 pl[2] = {0, 0};

			if (!cmd_payload2(allocs[5], aggr_at[j], pl,
					  NULL) ||
			    pl[0] != aggr[j][0] || pl[1] != aggr[j][1]) {
				pr_info(TAG "variant=%d FAIL type22-prep fe44-extrap-aggr cmd[%u] readback=%02x %02x want %02x %02x, injection disabled\n",
					variant, aggr_at[j], pl[0],
					pl[1], aggr[j][0], aggr[j][1]);
				goto fail_free;
			}
		}
		for (j = 0; j < 2; j++) {
			u8 pl[2] = {0, 0};

			if (!cmd_payload2(allocs[6], cons_at[j], pl,
					  NULL) ||
			    pl[0] != cons[j][0] || pl[1] != cons[j][1]) {
				pr_info(TAG "variant=%d FAIL type22-prep fe44-extrap-cons cmd[%u] readback=%02x %02x want %02x %02x, injection disabled\n",
					variant, cons_at[j], pl[0],
					pl[1], cons[j][0], cons[j][1]);
				goto fail_free;
			}
		}
		{
			u8 pl[2] = {0, 0};

			if (!cmd_payload2(allocs[7], 1, pl, NULL) ||
			    pl[0] != 0x71 || pl[1] != 0xc0 ||
			    !cmd_payload2(allocs[7], 2, pl, NULL) ||
			    pl[0] != 0x4d || pl[1] != 0x3c) {
				pr_info(TAG "variant=%d FAIL type22-prep fe44-first readback=%02x %02x want 71c0/4d3c, injection disabled\n",
					variant, pl[0], pl[1]);
				goto fail_free;
			}
		}
		pr_info(TAG "variant=%d type22-prep fe44-extrap diag stock144=71 80/4d 3f aggr(var20)=71 dc/4c d7+block2 4c 00 cons(var21)=71 c0/4d 3c+block2 stock 4d 00, own tx_buf readback PASS\n",
			variant);
	}
	for (i = 1; i <= 7; i++)
		g_t22_cmds[i] = allocs[i];
	g_t22_count[1] = 21; g_t22_count[2] = 21;
	g_t22_count[3] = 12; g_t22_count[4] = 3;
	g_t22_count[5] = 12; g_t22_count[6] = 12;
	g_t22_count[7] = 6;
	g_t22_state = state9;
	g_t22_orig_state = state22;
	g_t22_orig_count = count22;
	g_t22_orig_cmds = cmds22;
	g_t22_ready = true;
	pr_info(TAG "variant=%d type22-prep PASS kind1 type9 count21 kind2 type9+8a0f count21 kind3 fe44-subset count12 kind4 49-7c3e count3 kind5 fe44-extrap-aggr(71dc/4cd7/4c00) count12 kind6 fe44-extrap-cons(71c0/4d3c) count12 kind7 fe44-cons-first count6 state=%u(from type9) orig type22 state=%u count0 cmds=%px, arrays leaked on purpose reboot reclaims\n",
		variant, state9, state22, cmds22);
	return true;
fail_free:
	for (i = 1; i <= 7; i++)
		kfree(allocs[i]);
	for (i = 0; i < 10; i++)
		kfree(tx_alloc[i]);
	pr_info(TAG "variant=%d FAIL type22-prep alloc/copy, injection disabled, retry at set_mode 150\n",
		variant);
	return false;
}

static bool oc_type22_header(void *priv, u32 *state, u32 *count,
			     void **cmds)
{
	return ptr_ok(priv) && rd(priv, 0x210 + 4, state, 4) &&
	       rd(priv, 0x210 + 8, count, 4) &&
	       rd(priv, 0x210 + 0x10, cmds, 8);
}

static int oc_type22_which(void *cmds, u32 count)
{
	int k;

	for (k = 1; k <= 7; k++)
		if (cmds == g_t22_cmds[k] && count == g_t22_count[k])
			return k;
	return 0;
}

static void oc_type22_restore(int variant, u32 refresh)
{
	u32 state = 0, count = 0;
	void *cmds = NULL;
	int which;

	if (!g_t22_ready || !g_t22_active_kind)
		return;
	if (!oc_type22_header(g_priv_saved, &state, &count, &cmds)) {
		pr_info(TAG "variant=%d FAIL type22 restore header read refresh=%u\n",
			variant, refresh);
		return;
	}
	if (count == 0) {
		pr_info(TAG "variant=%d type22 restore diag refresh=%u slot already empty state=%u cmds=%px\n",
			variant, refresh, state, cmds);
		g_t22_active_kind = 0;
		return;
	}
	which = oc_type22_which(cmds, count);
	if (!which) {
		pr_info(TAG "variant=%d FAIL type22 restore unknown header state=%u count=%u cmds=%px, not touching\n",
			variant, state, count, cmds);
		g_t22_active_kind = 0;
		return;
	}
	/* count=0 first so a concurrent post_switch sends nothing */
	*(volatile u32 *)((char *)g_priv_saved + 0x210 + 8) = 0;
	*(void *volatile *)((char *)g_priv_saved + 0x210 + 0x10) =
		g_t22_orig_cmds;
	*(volatile u32 *)((char *)g_priv_saved + 0x210 + 4) =
		g_t22_orig_state;
	pr_info(TAG "variant=%d type22 restore refresh=%u kind=%d(%s) -> empty orig state=%u count0 cmds=%px\n",
		variant, refresh, which, oc_type22_name(which),
		g_t22_orig_state, g_t22_orig_cmds);
	g_t22_active_kind = 0;
}

static void oc_type22_apply(int variant, u32 refresh, int kind)
{
	u32 state = 0, count = 0;
	void *cmds = NULL;
	int which;

	if (!kind)
		return;
	if (!g_t22_ready) {
		pr_info(TAG "variant=%d FAIL type22 apply refresh=%u kind=%d(%s) not prepared (see type22-prep FAIL lines), post_switch sends stock empty slot\n",
			variant, refresh, kind, oc_type22_name(kind));
		return;
	}
	if (g_t22_active_kind == kind)
		return;
	if (!oc_type22_header(g_priv_saved, &state, &count, &cmds)) {
		pr_info(TAG "variant=%d FAIL type22 apply header read refresh=%u kind=%d\n",
			variant, refresh, kind);
		return;
	}
	which = oc_type22_which(cmds, count);
	if (!(count == 0 && cmds == g_t22_orig_cmds) && !which) {
		pr_info(TAG "variant=%d FAIL type22 apply unknown header state=%u count=%u cmds=%px want empty orig or our kind, not touching\n",
			variant, state, count, cmds);
		return;
	}
	/* state/cmds first, count last publishes the sequence */
	*(volatile u32 *)((char *)g_priv_saved + 0x210 + 4) = g_t22_state;
	*(void *volatile *)((char *)g_priv_saved + 0x210 + 0x10) =
		g_t22_cmds[kind];
	*(volatile u32 *)((char *)g_priv_saved + 0x210 + 8) =
		g_t22_count[kind];
	g_t22_active_kind = kind;
	if (kind == 5)
		pr_info(TAG "variant=%d fe44-extrap apply AGGRESSIVE seq=fe44 71dc 4cd7 7800 7900 fe00 fe44 7100 4c00 7809 79cf fe00 (71 log2 7.78, 4x combined 4cd7)\n",
			variant);
	if (kind == 7)
		pr_info(TAG "variant=%d fe44-first apply seq=fe44 71c0 4d3c 7800 7900 fe00 ONLY (no block2 7100/4d00 zeroing, order same as var21)\n",
			variant);
	if (kind == 6)
		pr_info(TAG "variant=%d fe44-extrap apply CONSERVATIVE seq=fe44 71c0 4d3c 7800 7900 fe00 fe44 7100 4d00 7809 79cf fe00 (71 log2 7.58, 4d value period-scaled 3f*144/150=3c)\n",
			variant);
	pr_info(TAG "variant=%d type22 apply refresh=%u kind=%d(%s) count=%u state=%u (dsi_panel_post_switch will send it; cb never modified)\n",
		variant, refresh, kind, oc_type22_name(kind),
		g_t22_count[kind], g_t22_state);
}

/* ---------------- LTPO ---------------- */
static void oc_ltpo_capture(void *vivo, int variant, const char *where)
{
	int i;
	u32 tmp[4];

	if (!ptr_ok(vivo))
		return;
	for (i = 0; i < 4; i++)
		if (!rd(vivo, ltpo_offs[i], &tmp[i], 4)) {
			pr_info(TAG "variant=%d FAIL ltpo capture %s off=%x\n",
				variant, where, ltpo_offs[i]);
			return;
		}
	if (tmp[0] == TARGET_REFRESH && tmp[1] == TARGET_REFRESH &&
	    tmp[2] == TARGET_REFRESH && tmp[3] == TARGET_REFRESH &&
	    g_ltpo_captured) {
		pr_info(TAG "variant=%d ltpo capture %s skipped all-150 polluted, keep orig %u/%u/%u/%u\n",
			variant, where, g_ltpo_orig[0], g_ltpo_orig[1],
			g_ltpo_orig[2], g_ltpo_orig[3]);
		return;
	}
	for (i = 0; i < 4; i++)
		g_ltpo_orig[i] = tmp[i];
	g_ltpo_captured = true;
	pr_info(TAG "variant=%d ltpo capture %s orig 458=%u 464=%u 468=%u 46c=%u\n",
		variant, where, g_ltpo_orig[0], g_ltpo_orig[1],
		g_ltpo_orig[2], g_ltpo_orig[3]);
}

static void oc_ltpo_apply(void *vivo, int variant, const char *where)
{
	int i;
	u32 cur[4];

	if (!ptr_ok(vivo)) {
		pr_info(TAG "variant=%d FAIL ltpo apply %s vivo=%px\n",
			variant, where, vivo);
		return;
	}
	if (!g_ltpo_captured)
		oc_ltpo_capture(vivo, variant, where);
	if (!g_ltpo_captured)
		return;
	for (i = 0; i < 4; i++) {
		rd(vivo, ltpo_offs[i], &cur[i], 4);
		*(volatile u32 *)((char *)vivo + ltpo_offs[i]) = TARGET_REFRESH;
	}
	g_ltpo_applied = true;
	pr_info(TAG "variant=%d ltpo apply %s 458 %u->150 464 %u->150 468 %u->150 46c %u->150 (orig %u/%u/%u/%u)\n",
		variant, where, cur[0], cur[1], cur[2], cur[3],
		g_ltpo_orig[0], g_ltpo_orig[1], g_ltpo_orig[2], g_ltpo_orig[3]);
}

static void oc_ltpo_restore(void *vivo, int variant, const char *where)
{
	int i;

	if (!g_ltpo_applied)
		return;
	if (!ptr_ok(vivo) || !g_ltpo_captured) {
		pr_info(TAG "variant=%d FAIL ltpo restore %s vivo=%px captured=%d\n",
			variant, where, vivo, g_ltpo_captured);
		return;
	}
	for (i = 0; i < 4; i++)
		*(volatile u32 *)((char *)vivo + ltpo_offs[i]) = g_ltpo_orig[i];
	g_ltpo_applied = false;
	pr_info(TAG "variant=%d ltpo restore %s -> orig %u/%u/%u/%u\n",
		variant, where, g_ltpo_orig[0], g_ltpo_orig[1],
		g_ltpo_orig[2], g_ltpo_orig[3]);
}

/* ---------------- append 150 (v11/v16, variant-tagged) ---------------- */
static bool oc_clone_asic_entry(void *priv, void *panel, int variant)
{
	void *head = (char *)priv + 0x1918, *cur = NULL, *e144 = NULL;
	void *vivo = NULL;
	u32 fps454 = 0, n = 0;
	u8 entry[40];

	if (rd(panel, 0x8e0, &vivo, 8) && ptr_ok(vivo))
		rd(vivo, 0x454, &fps454, 4);
	{ int t; for (t = 0; t < 2; t++) {
		unsigned int off = t ? 0x1188 : 0x1170;
		void *cmds = NULL, *tx = NULL; u32 cnt = 0, st = 0;
		u64 tl = 0; u8 pl[4] = {0};
		rd(priv, off + 4, &st, 4); rd(priv, off + 8, &cnt, 4);
		rd(priv, off + 0x10, &cmds, 8);
		if (ptr_ok(cmds)) { rd(cmds, 8, &tl, 8); rd(cmds, 0x10, &tx, 8);
			if (ptr_ok(tx)) rd(tx, 0, pl, 4); }
		pr_info(TAG "variant=%d asic%u payload diag state=%u count=%u tx_len=%llu payload=%02x %02x %02x %02x\n",
			variant, 186 + t, st, cnt, tl, pl[0], pl[1], pl[2], pl[3]);
	} }
	pr_info(TAG "variant=%d asic list head=%px priv=%px vivo454=%u\n",
		variant, head, priv, fps454);
	if (!rd(head, 0, &cur, 8) || !ptr_ok(cur)) {
		pr_info(TAG "variant=%d FAIL asic list head read cur=%px\n",
			variant, cur);
		return false;
	}
	if (cur == head) {
		static const u32 from_fps[] = {60, 90, 120, 144, 150};
		char *name = kmalloc(16, GFP_KERNEL);
		void *entries[5] = {0};
		int i;

		if (!name)
			return false;
		memcpy(name, "asic-oc150", 11);
		for (i = 0; i < 5; i++) {
			entries[i] = kmalloc(40, GFP_KERNEL);
			if (!entries[i]) {
				pr_info(TAG "variant=%d FAIL asic alloc entry fps=%u\n",
					variant, from_fps[i]);
				return false;
			}
		}
		for (i = 0; i < 5; i++) {
			void *ne = entries[i], *first = NULL;

			if (!rd(head, 0, &first, 8) || !ptr_ok(first)) {
				pr_info(TAG "variant=%d FAIL asic create entry fps=%u\n",
					variant, from_fps[i]);
				return false;
			}
			memset(ne, 0, 40);
			*(u32 *)((char *)ne + 0x10) = from_fps[i];
			*(void **)((char *)ne + 0x18) = (char *)priv + 0x1188;
			*(void **)((char *)ne + 0x20) = name;
			*(void **)ne = first;
			*(void **)((char *)ne + 8) = head;
			*(void **)((char *)first + 8) = ne;
			*(void **)head = ne;
			pr_info(TAG "variant=%d asic list created entry fps=%u\n",
				variant, from_fps[i]);
		}
		return true;
	}
	while (cur != head && n < 16) {
		u32 fps = 0;
		void *next = NULL, *cmd_set = NULL;

		if (!ptr_ok(cur) || !rd(cur, 0x10, &fps, 4) ||
		    !rd(cur, 0, &next, 8) || !rd(cur, 0x18, &cmd_set, 8)) {
			pr_info(TAG "variant=%d FAIL asic list[%u] entry read\n",
				variant, n);
			return false;
		}
		pr_info(TAG "variant=%d asic list[%u] fps=%u vivo454=%u\n",
			variant, n, fps, fps454);
		if (fps == TARGET_REFRESH)
			return true;
		if (!refresh_known(fps) || !ptr_ok(cmd_set)) {
			pr_info(TAG "variant=%d FAIL asic list[%u] fps=%u unknown\n",
				variant, n, fps);
			return false;
		}
		if (fps == 144)
			e144 = cur;
		cur = next;
		n++;
	}
	if (cur != head || !e144) {
		pr_info(TAG "variant=%d FAIL asic list end n=%u e144=%px\n",
			variant, n, e144);
		return false;
	}
	if (!rd(e144, 0, entry, sizeof(entry)))
		return false;
	{
		void *ne = kmalloc(40, GFP_KERNEL);
		void *first = NULL;

		if (!ne)
			return false;
		memcpy(ne, entry, 40);
		*(u32 *)((char *)ne + 0x10) = TARGET_REFRESH;
		if (!rd(head, 0, &first, 8) || !ptr_ok(first)) {
			kfree(ne);
			return false;
		}
		*(void **)ne = first;
		*(void **)((char *)ne + 8) = head;
		*(void **)((char *)first + 8) = ne;
		*(void **)head = ne;
		pr_info(TAG "variant=%d asic list cloned 144 entry -> fps=150\n",
			variant);
	}
	return true;
}

static bool down_prepare_one(void *priv, int variant, gfp_t gfp);
static bool full_prepare_one(void *priv, int variant, gfp_t gfp);
static bool res150_prepare_one(void *priv, int variant, gfp_t gfp);
static void oc_do_append(struct work_struct *w)
{
	void *display = g_display, *panel = NULL, *modes = NULL, *priv, *dsc;
	void *vivo = NULL;
	u32 count = 0, i, idx144 = MAX_MODES;
	u8 *new_modes, *clone;
	int variant = atomic_read(&g_variant);

	if (!ptr_ok(display))
		goto fail;
	mutex_lock((struct mutex *)((char *)display + 0x48));
	if (!rd(display, 0x110, &panel, 8) || !ptr_ok(panel)) {
		pr_info(TAG "variant=%d FAIL append panel=%px\n", variant, panel);
		goto fail_unlock;
	}
	if (!rd(panel, 0x5ac, &count, 4) || count < 4 || count > MAX_MODES - 1) {
		pr_info(TAG "variant=%d FAIL append count=%u\n", variant, count);
		goto fail_unlock;
	}
	if (!rd(display, 0x320, &modes, 8) || !ptr_ok(modes)) {
		pr_info(TAG "variant=%d FAIL append modes=%px count=%u\n",
			variant, modes, count);
		goto fail_unlock;
	}
	if (copy_from_kernel_nofault(snap, modes, count * MODE_SIZE)) {
		pr_info(TAG "variant=%d FAIL append snap read count=%u\n",
			variant, count);
		goto fail_unlock;
	}
	pr_info(TAG "variant=%d append diag count=%u modes=%px panel=%px\n",
		variant, count, modes, panel);
	for (i = 0; i < count; i++) {
		const u8 *m = snap + i * MODE_SIZE;
		u32 h = s32at(m, 0), v = s32at(m, 0x18), r = s32at(m, 0x2c);

		if (r == TARGET_REFRESH) {
			pr_info(TAG "variant=%d FAIL append 150 mode already present, nothing to do (reboot to retest clean)\n",
				variant);
			goto out_unlock;
		}
		pr_info(TAG "variant=%d mode[%u] %ux%u r=%u clk=%llu\n",
			variant, i, h, v, r, s64at(m, 0x30));
		if (!((h == 1440 && v == 3168) || (h == 1080 && v == 2376)) ||
		    !refresh_known(r)) {
			pr_info(TAG "variant=%d FAIL append mode[%u] %ux%u r=%u unknown\n",
				variant, i, h, v, r);
			goto fail_unlock;
		}
		if (h == 1440 && v == 3168 && r == 144) {
			if (idx144 != MAX_MODES) {
				pr_info(TAG "variant=%d FAIL append duplicate 144\n",
					variant);
				goto fail_unlock;
			}
			idx144 = i;
		}
	}
	if (idx144 == MAX_MODES) {
		pr_info(TAG "variant=%d FAIL append no 1440x3168x144 entry\n",
			variant);
		goto fail_unlock;
	}
	{
		const u8 *m = snap + idx144 * MODE_SIZE;

		if (s64at(m, 0x30) != STOCK144_CLK || m[0x48] != 1) {
			pr_info(TAG "variant=%d FAIL append 144 clk=%llu dsc_en=%u\n",
				variant, s64at(m, 0x30), m[0x48]);
			goto fail_unlock;
		}
		memcpy(&priv, m + 0xe0, 8);
		memcpy(&dsc, m + 0x50, 8);
		if (!ptr_ok(priv) || dsc != (char *)priv + 0x1558) {
			pr_info(TAG "variant=%d FAIL append priv=%px dsc=%px want priv+1558\n",
				variant, priv, dsc);
			goto fail_unlock;
		}
	}
	new_modes = kmalloc((count + 1) * MODE_SIZE, GFP_KERNEL);
	if (!new_modes) {
		pr_info(TAG "variant=%d FAIL append alloc new_modes\n", variant);
		goto fail_unlock;
	}
	if (!oc_clone_asic_entry(priv, panel, variant))
		pr_info(TAG "variant=%d WARN asic clone failed, append only\n",
			variant);
	/* save shared-priv anchors before publishing 150 */
	g_priv_saved = priv;
	g_panel_saved = panel;
	if (rd(panel, 0x8e0, &vivo, 8) && ptr_ok(vivo)) {
		u32 v454 = 0, v484 = 0;

		g_vivo_saved = vivo;
		rd(vivo, 0x454, &v454, 4);
		rd(vivo, 0x484, &v484, 4);
		pr_info(TAG "variant=%d append vivo diag vivo454=%u vivo484=%u\n",
			variant, v454, v484);
		oc_ltpo_capture(vivo, variant, "append");
	} else {
		pr_info(TAG "variant=%d FAIL append vivo read panel+8e0 vivo=%px (vivo-write variants will FAIL-log)\n",
			variant, vivo);
	}
	if (!oc_higher_prepare(priv, variant, GFP_KERNEL))
		pr_info(TAG "variant=%d WARN higher injection not ready, variants 5/12/13/14/19 will retry prepare at set_mode 150 then FAIL-log if still not ready, others unaffected\n",
			variant);
	if (!oc_type22_prepare(priv, variant, GFP_KERNEL))
		pr_info(TAG "variant=%d WARN type22 injection not ready, variants 15/16/17/18/19/20/21/23 will retry prepare at set_mode 150 then FAIL-log if still not ready, others unaffected\n",
			variant);
	if (!oc_after_prepare(priv, variant, GFP_KERNEL))
		pr_info(TAG "variant=%d WARN after injection not ready, variants 22/25/26/27/30/44 will retry prepare at set_mode 150 then FAIL-log if still not ready, others unaffected\n",
			variant);
	/* v26: prepare down/full HERE, before any timing_fix can
	 * rewrite shared 8a tx (v25 var40/41 false-negative root).
	 * Logs tagged with target variant number. */
	{ int v;
	  for (v = 31; v <= 38; v++)
		if (!down_prepare_one(priv, v, GFP_KERNEL))
			pr_info(TAG "variant=%d WARN down var%d not ready at append, retry at apply\n",
				variant, v);
	  for (v = 40; v <= 43; v++)
		if (!full_prepare_one(priv, v, GFP_KERNEL))
			pr_info(TAG "variant=%d WARN full var%d not ready at append, retry before timing_fix at set_mode 150\n",
				variant, v);
	  for (v = 45; v <= 48; v++)
		if (!res150_prepare_one(priv, v, GFP_KERNEL))
			pr_info(TAG "variant=%d WARN res150 var%d not ready at append, retry at set_mode 150\n",
				variant, v);
	}
	memcpy(new_modes, snap, count * MODE_SIZE);
	clone = new_modes + count * MODE_SIZE;
	memcpy(clone, snap + idx144 * MODE_SIZE, MODE_SIZE);
	*(u32 *)(clone + 0x2c) = TARGET_REFRESH;
	*(u64 *)(clone + 0x30) = TARGET_CLK;
	*(void **)((char *)display + 0x320) = new_modes;
	*(u32 *)((char *)panel + 0x5ac) = count + 1;
	pr_info(TAG "variant=%d PASS appended 150Hz mode count %u->%u clk=%llu higher_ready=%d type22_ready=%d\n",
		variant, count, count + 1, TARGET_CLK, g_higher_ready,
		g_t22_ready);
	pr_info(TAG "variant=%d next: connector re-enumeration + HWC restart, SF 1035 switch 144->150 per variant. reboot = rollback. panel firmware cap cannot be a variant\n",
		variant);
out_unlock:
	mutex_unlock((struct mutex *)((char *)display + 0x48));
	return;
fail_unlock:
	mutex_unlock((struct mutex *)((char *)display + 0x48));
fail:
	pr_info(TAG "variant=%d FAIL append validation mismatch, nothing written\n",
		variant);
}

static void oc_full_restore(int variant, u32 refresh);
static void oc_down_restore(int variant, u32 refresh);
static void oc_res150_restore(int variant, u32 refresh);
/* ---------------- v25 known-tier downclock isolation ----------------
 * System stays 144; on set_mode refresh=144 the type21 cmd_set of
 * the shared 144 priv is swapped for a KNOWN 120/90 register group
 * copied verbatim from dtbo dvt3 (entry24, parsed 2026-12-28).
 * If panel scan/TE follows the injected group, that group controls
 * scanout; if it stays 144, the group is excluded as scan control.
 * No extrapolated values anywhere. cb only ever cb01 (stock value,
 * read-only template byte, never a changed write). Variants:
 * 31 res-switch120 whole (22)   32 res-switch90 whole (22)
 * 33 timing120 only (7)         34 timing90 only (5)
 * 35 fe44-120 subset after stock timing (5+15=20, commit kept)
 * 36 fe44-90 subset after stock timing (5+15=20, commit kept)
 * 37 normal-fps triple + ASIC120 (3+5=8, ASIC both -> 3c8c)
 * 38 combo120: normal triple + res-switch120 (25) + ASIC120
 * Restore: any set_mode that is not (refresh=144 && var31..38)
 * restores stock type21 before timing/asic fix; ASIC restored by
 * oc_asic_fix stock path (3c8c added to known values). Exit too.
 * Trigger: switch 120 (id0) then 144 (id2); measure at SF 144. */
struct down_cmd { u8 len; u8 wait; u8 b[3]; };
#define DC2(a,b) {2,0,{a,b,0}}
#define DC2W(a,b,w) {2,w,{a,b,0}}
#define DC3(a,b,c) {3,0,{a,b,c}}
static const struct down_cmd down_res120[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0xfe,0x44),DC3(0x49,0x7c,0x3e),DC2(0x71,0x10),DC2(0x4e,0xdf),
	DC2(0x78,0x00),DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x8a,0x11),
	DC2(0x02,0x00),DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0x00),
	DC2(0x4e,0x00),DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),
	DC2(0x8a,0x11),DC2W(0xfb,0xaa,18),
};
static const struct down_cmd down_res90[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x02),
	DC2(0xfe,0x44),DC2(0x71,0x01),DC2(0x50,0x67),
	DC2(0x78,0x00),DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x8a,0x13),
	DC2(0x02,0x00),DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0x00),
	DC2(0x50,0x00),DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),
	DC2(0x8a,0x13),DC2W(0xfb,0xaa,24),
};
static const struct down_cmd down_tim120[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x44),DC3(0x49,0x7c,0x3e),
	DC2(0xfe,0x00),DC2(0xbc,0x01),DC2(0x8a,0x11),
};
static const struct down_cmd down_tim90[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x02),
	DC2(0x8a,0x13),
};
static const struct down_cmd down_stock144[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0x8a,0x10),
};
static const struct down_cmd down_fe120[] = {
	DC2(0xfe,0x44),DC3(0x49,0x7c,0x3e),DC2(0x71,0x10),DC2(0x4e,0xdf),
	DC2(0x78,0x00),DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x02,0x00),
	DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0x00),DC2(0x4e,0x00),
	DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),
};
static const struct down_cmd down_fe90[] = {
	DC2(0xfe,0x44),DC2(0x71,0x01),DC2(0x50,0x67),
	DC2(0x78,0x00),DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x02,0x00),
	DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0x00),DC2(0x50,0x00),
	DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),
};
static const struct down_cmd down_normal[] = {
	DC2(0xfe,0x40),DC2(0x75,0xfb),DC2(0xfe,0x00),
};
#define DOWN_N(a) (sizeof(a)/sizeof((a)[0]))
static void *g_down_cmds[8];
static u32 g_down_count[8];
static bool g_down_ready[8];
static int g_down_active = -1; /* variant-31 or -1 */
static int g_full_active = -1; /* 0=40 cons8a0f 1=41 aggr8a0f 2=42 cons8a10 3=43 aggr8a10 */
static void *g_down_orig_cmds;
static u32 g_down_orig_count;

static const char *down_name(int v)
{
	switch (v) {
	case 31: return "res-switch120-whole";
	case 32: return "res-switch90-whole";
	case 33: return "timing120-only";
	case 34: return "timing90-only";
	case 35: return "stock144+fe44-120";
	case 36: return "stock144+fe44-90";
	case 37: return "normal+timing144+asic120";
	case 38: return "normal+res-switch120+asic120";
	default: return "?";
	}
}

static void free_own_cmds(void *cmds, u32 n, int skip)
{
	u32 i;
	if (!cmds)
		return;
	for (i = 0; i < n; i++) {
		void *tx = NULL;
		if ((int)i == skip)
			continue;
		if (rd((char *)cmds + i * 64, 0x10, &tx, 8) &&
		    ptr_ok(tx))
			kfree(tx);
	}
	kfree(cmds);
}

static bool down_prepare_one(void *priv, int variant, gfp_t gfp)
{
	int idx = variant - 31;
	const struct down_cmd *parts[3];
	u32 lens[3], nparts = 0, total = 0, i, j, pos = 0;
	void *cmds21 = NULL;
	u32 count21 = 0;
	u8 tmpl[64];

	if (g_down_ready[idx])
		return true;
	switch (variant) {
	case 31: parts[0]=down_res120; lens[0]=DOWN_N(down_res120); nparts=1; break;
	case 32: parts[0]=down_res90; lens[0]=DOWN_N(down_res90); nparts=1; break;
	case 33: parts[0]=down_tim120; lens[0]=DOWN_N(down_tim120); nparts=1; break;
	case 34: parts[0]=down_tim90; lens[0]=DOWN_N(down_tim90); nparts=1; break;
	case 35: parts[0]=down_stock144; lens[0]=DOWN_N(down_stock144);
		 parts[1]=down_fe120; lens[1]=DOWN_N(down_fe120); nparts=2; break;
	case 36: parts[0]=down_stock144; lens[0]=DOWN_N(down_stock144);
		 parts[1]=down_fe90; lens[1]=DOWN_N(down_fe90); nparts=2; break;
	case 37: parts[0]=down_normal; lens[0]=DOWN_N(down_normal);
		 parts[1]=down_stock144; lens[1]=DOWN_N(down_stock144); nparts=2; break;
	case 38: parts[0]=down_normal; lens[0]=DOWN_N(down_normal);
		 parts[1]=down_res120; lens[1]=DOWN_N(down_res120); nparts=2; break;
	default: return false;
	}
	for (i = 0; i < nparts; i++)
		total += lens[i];
	/* fail-closed: stock type21 must be exact 144 seq, cb01 ro */
	if (!cmd_set_read(priv, 0x1f8, "down-prep type21", variant,
			  &count21, &cmds21))
		return false;
	if (count21 != 5) {
		pr_info(TAG "variant=%d FAIL down-prep %s type21 count=%u want stock 5, injection disabled\n",
			variant, down_name(variant), count21);
		return false;
	}
	for (i = 0; i < 5; i++) {
		u8 pl[2] = {0, 0};
		/* cmd[4] 8a10 stock OR 8a0f residue (shared tx) */
		if (!cmd_payload2(cmds21, i, pl, NULL) ||
		    pl[0] != down_stock144[i].b[0] ||
		    (pl[1] != down_stock144[i].b[1] &&
		     !(i == 4 && pl[0] == 0x8a && pl[1] == 0x0f))) {
			pr_info(TAG "variant=%d FAIL down-prep %s stock cmd[%u]=%02x %02x want %02x %02x, injection disabled\n",
				variant, down_name(variant), i, pl[0], pl[1],
				down_stock144[i].b[0], down_stock144[i].b[1]);
			return false;
		}
	}
	if (!rd(cmds21, 0, tmpl, 64))
		return false;
	g_down_cmds[idx] = kmalloc(total * 64, gfp);
	if (!g_down_cmds[idx]) {
		pr_info(TAG "variant=%d FAIL down-prep %s alloc\n",
			variant, down_name(variant));
		return false;
	}
	for (i = 0; i < nparts; i++) {
		for (j = 0; j < lens[i]; j++, pos++) {
			const struct down_cmd *dc = &parts[i][j];
			char *dst = (char *)g_down_cmds[idx] + pos * 64;
			u8 *tx = kmalloc(4, gfp);
			u8 back[3] = {0, 0, 0};
			if (!tx) {
				pr_info(TAG "variant=%d FAIL down-prep %s tx alloc cmd[%u]\n",
					variant, down_name(variant), pos);
				free_own_cmds(g_down_cmds[idx], pos, -1);
				g_down_cmds[idx] = NULL;
				return false;
			}
			memcpy(dst, tmpl, 64);
			memcpy(tx, dc->b, dc->len);
			*(u64 *)(dst + 8) = dc->len;
			*(void **)(dst + 0x10) = tx;
			*(u32 *)(dst + 0x2c) = dc->wait;
			if (!rd(tx, 0, back, dc->len) ||
			    memcmp(back, dc->b, dc->len)) {
				pr_info(TAG "variant=%d FAIL down-prep %s readback cmd[%u]=%02x %02x %02x want %02x %02x %02x\n",
					variant, down_name(variant), pos,
					back[0], back[1], back[2],
					dc->b[0], dc->b[1], dc->b[2]);
				free_own_cmds(g_down_cmds[idx], pos + 1, -1);
				g_down_cmds[idx] = NULL;
				return false;
			}
			if (dc->b[0] == 0xcb && dc->b[1] != 0x01) {
				pr_info(TAG "variant=%d FAIL down-prep %s cb value %02x not stock 01, refusing\n",
					variant, down_name(variant), dc->b[1]);
				free_own_cmds(g_down_cmds[idx], pos + 1, -1);
				g_down_cmds[idx] = NULL;
				return false;
			}
		}
	}
	g_down_count[idx] = total;
	if (!g_down_orig_cmds) {
		g_down_orig_cmds = cmds21;
		g_down_orig_count = count21;
	}
	g_down_ready[idx] = true;
	pr_info(TAG "variant=%d down-prep PASS %s count=%u known dtbo values only, cb01 read-only, own tx_bufs\n",
		variant, down_name(variant), total);
	return true;
}

static void oc_down_restore(int variant, u32 refresh)
{
	void *cur = NULL;
	u32 count = 0;
	if (g_down_active < 0)
		return;
	if (!ptr_ok(g_priv_saved) ||
	    !rd(g_priv_saved, 0x1f8 + 8, &count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur, 8) ||
	    cur != g_down_cmds[g_down_active] ||
	    count != g_down_count[g_down_active]) {
		pr_info(TAG "variant=%d FAIL down restore cur=%px count=%u active=%d, keep active for retry, not touching\n",
			variant, cur, count, g_down_active + 31);
		return;
	}
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) =
		g_down_orig_count;
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_down_orig_cmds;
	pr_info(TAG "variant=%d down restore refresh=%u type21 -> stock count=%u (was var%d %s)\n",
		variant, refresh, g_down_orig_count,
		g_down_active + 31, down_name(g_down_active + 31));
	pr_info(TAG "variant=%d WARN down restore: same-tier switch does NOT re-send type21/panel_switch, DDIC scan may stay at down value; need a REAL tier change (120->144 or 144->150) to flush stock seq and restore scan (v25 var31->39 residue lesson)\n",
		variant);
	g_down_active = -1;
}

static void oc_down_apply(int variant, u32 refresh)
{
	int idx = variant - 31;
	void *cur = NULL;
	u32 count = 0;
	oc_res150_restore(variant, refresh);
	if (g_full_active >= 0)
		oc_full_restore(variant, refresh);
	if (g_down_active == idx && variant != 37 && variant != 38)
		return;
	if (g_down_active >= 0 && g_down_active != idx)
		oc_down_restore(variant, refresh);
	if (g_down_active == idx)
		goto asic37;
	if (!g_down_ready[idx] &&
	    !down_prepare_one(g_priv_saved, variant, GFP_ATOMIC)) {
		pr_info(TAG "variant=%d FAIL down apply %s not prepared, stock 144 sent\n",
			variant, down_name(variant));
		return;
	}
	if (!rd(g_priv_saved, 0x1f8 + 8, &count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur, 8) ||
	    cur != g_down_orig_cmds || count != g_down_orig_count) {
		pr_info(TAG "variant=%d FAIL down apply %s cur=%px count=%u want orig %px/%u, not touching\n",
			variant, down_name(variant), cur, count,
			g_down_orig_cmds, g_down_orig_count);
		return;
	}
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_down_cmds[idx];
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) =
		g_down_count[idx];
	g_down_active = idx;
	pr_info(TAG "variant=%d down apply %s refresh=%u(system) type21 count=%u, measure panel fps/TE now, expect drop toward %s if group controls scan\n",
		variant, down_name(variant), refresh, g_down_count[idx],
		(variant == 32 || variant == 34 || variant == 36) ?
		"90" : "120");
	asic37:
	/* ASIC120 group for 37/38: both payloads -> known 3c8c.
	 * oc_asic_fix already ran (stock), restore on next switch. */
	if (variant == 37 || variant == 38) {
		static const u32 offs[2] = {0x1170, 0x1188};
		int k;
		for (k = 0; k < 2; k++) {
			void *cmds = NULL, *tx = NULL;
			u32 c = 0;
			u8 pl[4] = {0, 0, 0, 0};
			if (!cmd_set_read(g_priv_saved, offs[k],
					  "down asic", variant, &c, &cmds) ||
			    c != 1 || !rd(cmds, 0x10, &tx, 8) ||
			    !ptr_ok(tx) || !rd(tx, 0, pl, 4) ||
			    pl[0] != 0x52 || pl[1] != 0xff) {
				pr_info(TAG "variant=%d FAIL down asic off=%x read/head, ASIC part skipped\n",
					variant, offs[k]);
				continue;
			}
			*(volatile u8 *)((char *)tx + 2) = 0x3c;
			*(volatile u8 *)((char *)tx + 3) = 0x8c;
			rd(tx, 0, pl, 4);
			pr_info(TAG "variant=%d down asic off=%x -> %02x%02x%02x%02x (known fps120 value)\n",
				variant, offs[k], pl[0], pl[1], pl[2], pl[3]);
		}
	}
}

/* ---------------- v25 var40/41 + v26 var42/43 combo ----------------
 * One type21 tx count20: fe98 cb01 fe00 bc01 fe40 75f2 fe00
 * 8a(shared tx_buf, timing_fix sets 0f at 150 / restores 10)
 * fe44 <71/4x> 7800 7900 fe00 fe44 <71/4x> 7809 79cf fe00.
 * cons 71c0/4d3c, aggr 71dc/4cd7 (block2 = same extrapolated
 * pair + commit, like var30; aggr block2 is a new cell).
 * Plus baseline clk/host_cfg/ASIC32e1 and feature-gated
 * usecase force, vivo454/484, LTPO, porch, OSC. cb/bc stock
 * read-only. 40/41 want 8a0f (RISK lock90, test last);
 * 42/43 same seq but want 8a10 (no F_8A, most promising).
 * full_apply sets shared 8a tx to want explicitly so a direct
 * 40->42 / 42->40 switch cannot leak the other 8a value. */
static const struct down_cmd full_cons[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0xfe,0x40),DC2(0x75,0xf2),DC2(0xfe,0x00),DC2(0x8a,0x10),
	DC2(0xfe,0x44),DC2(0x71,0xc0),DC2(0x4d,0x3c),DC2(0x78,0x00),
	DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0xfe,0x44),DC2(0x71,0xc0),
	DC2(0x4d,0x3c),DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),
};
static const struct down_cmd full_aggr[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0xfe,0x40),DC2(0x75,0xf2),DC2(0xfe,0x00),DC2(0x8a,0x10),
	DC2(0xfe,0x44),DC2(0x71,0xdc),DC2(0x4c,0xd7),DC2(0x78,0x00),
	DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0xfe,0x44),DC2(0x71,0xdc),
	DC2(0x4c,0xd7),DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),
};
static void *g_full_cmds[4];
static bool g_full_ready[4];
static bool full_prepare_one(void *priv, int variant, gfp_t gfp)
{
	int idx = variant - 40;
	const struct down_cmd *seq = (idx & 1) ? full_aggr : full_cons;
	u32 total = DOWN_N(full_cons), i;
	void *cmds21 = NULL;
	u32 count21 = 0;
	u8 tmpl[64];
	void *stock8a_tx = NULL;

	if (g_full_ready[idx])
		return true;
	if (!cmd_set_read(priv, 0x1f8, "full-prep type21", variant,
			  &count21, &cmds21) || count21 != 5) {
		pr_info(TAG "variant=%d FAIL full-prep type21 count=%u want stock 5, combo disabled\n",
			variant, count21);
		return false;
	}
	for (i = 0; i < 5; i++) {
		u8 pl[2] = {0, 0};
		/* cmd[4] 8a10 stock OR 8a0f residue (shared tx) */
		if (!cmd_payload2(cmds21, i, pl, NULL) ||
		    pl[0] != down_stock144[i].b[0] ||
		    (pl[1] != down_stock144[i].b[1] &&
		     !(i == 4 && pl[0] == 0x8a && pl[1] == 0x0f))) {
			pr_info(TAG "variant=%d FAIL full-prep stock cmd[%u]=%02x %02x, combo disabled\n",
				variant, i, pl[0], pl[1]);
			return false;
		}
	}
	if (!rd(cmds21, 0, tmpl, 64) ||
	    !rd((char *)cmds21 + 4 * 64, 0x10, &stock8a_tx, 8) ||
	    !ptr_ok(stock8a_tx))
		return false;
	g_full_cmds[idx] = kmalloc(total * 64, gfp);
	if (!g_full_cmds[idx])
		return false;
	for (i = 0; i < total; i++) {
		char *dst = (char *)g_full_cmds[idx] + i * 64;
		u8 back[2] = {0, 0};
		memcpy(dst, tmpl, 64);
		*(u64 *)(dst + 8) = seq[i].len;
		*(u32 *)(dst + 0x2c) = seq[i].wait;
		if (i == 7) {
			/* shared stock 8a tx_buf: timing_fix owns
			 * 0f-at-150 / 10-restore, single source */
			*(void **)(dst + 0x10) = stock8a_tx;
			continue;
		}
		{
			u8 *tx = kmalloc(4, gfp);
			if (!tx) {
				pr_info(TAG "variant=%d FAIL full-prep tx alloc cmd[%u]\n",
					variant, i);
				free_own_cmds(g_full_cmds[idx], i, 7);
				g_full_cmds[idx] = NULL;
				return false;
			}
			memcpy(tx, seq[i].b, seq[i].len);
			*(void **)(dst + 0x10) = tx;
		}
		if (!cmd_payload2(g_full_cmds[idx], i, back, NULL) ||
		    back[0] != seq[i].b[0] || back[1] != seq[i].b[1] ||
		    (seq[i].b[0] == 0xcb && seq[i].b[1] != 0x01) ||
		    (seq[i].b[0] == 0xbc && seq[i].b[1] != 0x01)) {
			pr_info(TAG "variant=%d FAIL full-prep readback cmd[%u]=%02x %02x want %02x %02x cb/bc stock only\n",
				variant, i, back[0], back[1],
				seq[i].b[0], seq[i].b[1]);
			free_own_cmds(g_full_cmds[idx], i + 1, 7);
			g_full_cmds[idx] = NULL;
			return false;
		}
	}
	if (!g_down_orig_cmds) {
		g_down_orig_cmds = cmds21;
		g_down_orig_count = count21;
	}
	g_full_ready[idx] = true;
	pr_info(TAG "variant=%d full-prep PASS %s count=%u higher-triple+8a(shared,want %02x)+fe44-%s+commit cb01/bc01 read-only\n",
		variant, (idx & 1) ? "aggr71dc/4cd7" : "cons71c0/4d3c",
		total, idx < 2 ? 0x0f : 0x10, (idx & 1) ? "aggr" : "cons");
	for (i = 0; i < total; i++) {
		u8 pl[2] = {0, 0};
		if (cmd_payload2(g_full_cmds[idx], i, pl, NULL))
			pr_info(TAG "variant=%d full-prep cmd[%u] payload=%02x %02x%s\n",
				variant, i, pl[0], pl[1],
				i == 7 ? " (shared 8a, value set at apply)" : "");
	}
	return true;
}

static void oc_full_restore(int variant, u32 refresh)
{
	void *cur = NULL;
	u32 count = 0;
	if (g_full_active < 0)
		return;
	if (!ptr_ok(g_priv_saved) ||
	    !rd(g_priv_saved, 0x1f8 + 8, &count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur, 8) ||
	    cur != g_full_cmds[g_full_active] || count != 20) {
		pr_info(TAG "variant=%d FAIL full restore cur=%px count=%u active=%d, keep active for retry, not touching\n",
			variant, cur, count, g_full_active + 40);
		return;
	}
	{ /* shared 8a tx back to stock 10 (timing_fix/apply may
	   * re-set it right after; never leave 0f residue) */
		u8 pl[2] = {0, 0}; void *tx = NULL;
		if (cmd_payload2(g_full_cmds[g_full_active], 7, pl, &tx) &&
		    pl[0] == 0x8a && (pl[1] == 0x10 || pl[1] == 0x0f)) {
			*(volatile u8 *)((char *)tx + 1) = 0x10;
			pr_info(TAG "variant=%d full restore shared8a %02x -> 10 (stock)\n",
				variant, pl[1]);
		} else {
			pr_info(TAG "variant=%d FAIL full restore shared8a payload=%02x %02x unknown, not touching\n",
				variant, pl[0], pl[1]);
		}
	}
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) =
		g_down_orig_count;
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_down_orig_cmds;
	pr_info(TAG "variant=%d full restore refresh=%u type21 -> stock count=%u (was var%d)\n",
		variant, refresh, g_down_orig_count, g_full_active + 40);
	g_full_active = -1;
}

static void oc_full_apply(int variant, u32 refresh)
{
	int idx = variant - 40;
	void *cur = NULL;
	u32 count = 0;
	oc_res150_restore(variant, refresh);
	if (g_down_active >= 0)
		oc_down_restore(variant, refresh);
	if (g_full_active == idx)
		return;
	if (g_full_active >= 0)
		oc_full_restore(variant, refresh);
	if (!g_full_ready[idx] &&
	    !full_prepare_one(g_priv_saved, variant, GFP_ATOMIC)) {
		pr_info(TAG "variant=%d FAIL full apply not prepared, stock sent\n",
			variant);
		return;
	}
	if (!rd(g_priv_saved, 0x1f8 + 8, &count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur, 8) ||
	    cur != g_down_orig_cmds || count != g_down_orig_count) {
		pr_info(TAG "variant=%d FAIL full apply cur=%px count=%u want orig, not touching\n",
			variant, cur, count);
		return;
	}
	{ /* explicit want-8a: 40/41=0f, 42/43=10. Do not rely on
	   * timing_fix order (v25 false negative / direct-switch
	   * residue). Fail-closed on unknown value: no swap. */
		u8 pl[2] = {0, 0}; void *tx = NULL;
		u8 want8a = idx < 2 ? 0x0f : 0x10;
		if (!cmd_payload2(g_full_cmds[idx], 7, pl, &tx) ||
		    pl[0] != 0x8a || (pl[1] != 0x10 && pl[1] != 0x0f)) {
			pr_info(TAG "variant=%d FAIL full apply shared8a payload=%02x %02x unknown, combo NOT applied\n",
				variant, pl[0], pl[1]);
			return;
		}
		*(volatile u8 *)((char *)tx + 1) = want8a;
		if (!rd(tx, 0, pl, 2) || pl[1] != want8a) {
			pr_info(TAG "variant=%d FAIL full apply shared8a readback=%02x %02x want 8a %02x, combo NOT applied\n",
				variant, pl[0], pl[1], want8a);
			return;
		}
		pr_info(TAG "variant=%d full apply shared8a -> 8a %02x (explicit, idx=%d)\n",
			variant, want8a, idx);
	}
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_full_cmds[idx];
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) = 20;
	g_full_active = idx;
	{
		u8 pl8a[2] = {0, 0}; u32 i;
		cmd_payload2(g_full_cmds[idx], 7, pl8a, NULL);
		pr_info(TAG "variant=%d full apply ALL-COMBO %s refresh=150 type21 count=20 shared8a=%02x %02x (want 8a %02x)%s\n",
			variant, (idx & 1) ? "aggr" : "cons",
			pl8a[0], pl8a[1], idx < 2 ? 0x0f : 0x10,
			idx < 2 ? " RISK lock90/black" : " 8a10 no-8a-cell");
		for (i = 0; i < 20; i++) {
			u8 pl[2] = {0, 0};
			if (cmd_payload2(g_full_cmds[idx], i, pl, NULL))
				pr_info(TAG "variant=%d full apply cmd[%u] payload=%02x %02x\n",
					variant, i, pl[0], pl[1]);
			else
				pr_info(TAG "variant=%d FAIL full apply cmd[%u] payload read\n",
					variant, i);
		}
	}
}


/* ---------------- v27 var45/46 whole res-switch 150 ----------------
 * Whole type9 shape (21 cmds) extrapolated to 150, spliced into
 * type21: same slot/mechanism as positive var31 res120 and
 * var40-44 (type22 rejected: sent before panel_switch/type21,
 * stock type21 would follow it). Both fe44 blocks carry the
 * extrapolated pair + 7809/79cf commit (var30/42/43 commit cell,
 * no block2 zeroing); cb01/bc01/both 8a10/0200/f1a3/fbaa wait15
 * stock unchanged. Own tx_bufs for every cmd (stock payloads
 * never touched, timing_fix cannot rewrite our 8a10s).
 * Fail-closed: stock type21 must be exact 144 seq (8a0f residue
 * accepted) at prepare; apply only onto orig cmds/count5;
 * restore stock on any non-(150+45/46) switch and at exit. */
static const struct down_cmd res150_cons[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0xfe,0x44),DC2(0x71,0xc0),DC2(0x4d,0x3c),DC2(0x78,0x00),
	DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x8a,0x10),DC2(0x02,0x00),
	DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0xc0),DC2(0x4d,0x3c),
	DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),DC2(0x8a,0x10),
	DC2W(0xfb,0xaa,15),
};
static const struct down_cmd res150_aggr[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0xfe,0x44),DC2(0x71,0xdc),DC2(0x4c,0xd7),DC2(0x78,0x00),
	DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x8a,0x10),DC2(0x02,0x00),
	DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0xdc),DC2(0x4c,0xd7),
	DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),DC2(0x8a,0x10),
	DC2W(0xfb,0xaa,15),
};
static const struct down_cmd res150_cons_zero[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0xfe,0x44),DC2(0x71,0xc0),DC2(0x4d,0x3c),DC2(0x78,0x00),
	DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x8a,0x10),DC2(0x02,0x00),
	DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0x00),DC2(0x4d,0x00),
	DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),DC2(0x8a,0x10),
	DC2W(0xfb,0xaa,15),
};
static const struct down_cmd res150_aggr_zero[] = {
	DC2(0xfe,0x98),DC2(0xcb,0x01),DC2(0xfe,0x00),DC2(0xbc,0x01),
	DC2(0xfe,0x44),DC2(0x71,0xdc),DC2(0x4c,0xd7),DC2(0x78,0x00),
	DC2(0x79,0x00),DC2(0xfe,0x00),DC2(0x8a,0x10),DC2(0x02,0x00),
	DC2(0xf1,0xa3),DC2(0xfe,0x44),DC2(0x71,0x00),DC2(0x4c,0x00),
	DC2(0x78,0x09),DC2(0x79,0xcf),DC2(0xfe,0x00),DC2(0x8a,0x10),
	DC2W(0xfb,0xaa,15),
};
static void *g_res_cmds[4];
static bool g_res_ready[4];
static int g_res_active = -1; /* 0=45 1=46 2=47 3=48 */
static const char *res150_name(int idx)
{
	switch (idx) {
	case 0: return "cons-commit71c0/4d3c+71c0/4d3c";
	case 1: return "aggr-commit71dc/4cd7+71dc/4cd7";
	case 2: return "cons-zero71c0/4d3c+7100/4d00";
	default: return "aggr-zero71dc/4cd7+7100/4c00";
	}
}

static bool res150_prepare_one(void *priv, int variant, gfp_t gfp)
{
	int idx = variant - 45;
	const struct down_cmd *seq = idx == 0 ? res150_cons :
		idx == 1 ? res150_aggr :
		idx == 2 ? res150_cons_zero : res150_aggr_zero;
	u32 total = DOWN_N(res150_cons), i;
	void *cmds21 = NULL;
	u32 count21 = 0;
	u8 tmpl[64];

	if (idx < 0 || idx > 3)
		return false;
	if (g_res_ready[idx])
		return true;
	if (!cmd_set_read(priv, 0x1f8, "res150-prep type21", variant,
			  &count21, &cmds21) || count21 != 5) {
		pr_info(TAG "variant=%d FAIL res150-prep type21 count=%u want stock 5, injection disabled\n",
			variant, count21);
		return false;
	}
	for (i = 0; i < 5; i++) {
		u8 pl[2] = {0, 0};
		/* cmd[4] 8a10 stock OR 8a0f residue (shared tx) */
		if (!cmd_payload2(cmds21, i, pl, NULL) ||
		    pl[0] != down_stock144[i].b[0] ||
		    (pl[1] != down_stock144[i].b[1] &&
		     !(i == 4 && pl[0] == 0x8a && pl[1] == 0x0f))) {
			pr_info(TAG "variant=%d FAIL res150-prep stock cmd[%u]=%02x %02x want %02x %02x, injection disabled\n",
				variant, i, pl[0], pl[1],
				down_stock144[i].b[0], down_stock144[i].b[1]);
			return false;
		}
	}
	if (!rd(cmds21, 0, tmpl, 64))
		return false;
	g_res_cmds[idx] = kmalloc(total * 64, gfp);
	if (!g_res_cmds[idx]) {
		pr_info(TAG "variant=%d FAIL res150-prep alloc\n", variant);
		return false;
	}
	for (i = 0; i < total; i++) {
		char *dst = (char *)g_res_cmds[idx] + i * 64;
		u8 back[2] = {0, 0};
		u32 wait = 0;
		u8 *tx = kmalloc(4, gfp);
		if (!tx) {
			pr_info(TAG "variant=%d FAIL res150-prep tx alloc cmd[%u]\n",
				variant, i);
			free_own_cmds(g_res_cmds[idx], i, -1);
			g_res_cmds[idx] = NULL;
			return false;
		}
		memcpy(dst, tmpl, 64);
		memcpy(tx, seq[i].b, seq[i].len);
		*(u64 *)(dst + 8) = seq[i].len;
		*(void **)(dst + 0x10) = tx;
		*(u32 *)(dst + 0x2c) = seq[i].wait;
		rd(dst, 0x2c, &wait, 4);
		if (!cmd_payload2(g_res_cmds[idx], i, back, NULL) ||
		    back[0] != seq[i].b[0] || back[1] != seq[i].b[1] ||
		    wait != seq[i].wait ||
		    (seq[i].b[0] == 0xcb && seq[i].b[1] != 0x01) ||
		    (seq[i].b[0] == 0xbc && seq[i].b[1] != 0x01) ||
		    (seq[i].b[0] == 0x8a && seq[i].b[1] != 0x10)) {
			pr_info(TAG "variant=%d FAIL res150-prep readback cmd[%u]=%02x %02x wait=%u want %02x %02x wait=%u cb/bc/8a stock only\n",
				variant, i, back[0], back[1], wait,
				seq[i].b[0], seq[i].b[1], seq[i].wait);
			free_own_cmds(g_res_cmds[idx], i + 1, -1);
			g_res_cmds[idx] = NULL;
			return false;
		}
	}
	if (!g_down_orig_cmds) {
		g_down_orig_cmds = cmds21;
		g_down_orig_count = count21;
	}
	g_res_ready[idx] = true;
	pr_info(TAG "variant=%d res150-prep PASS %s whole-res count=%u +7809/79cf cb01/bc01/8a10x2/0200/f1a3/fbaa-wait15 stock own tx_bufs\n",
		variant, res150_name(idx), total);
	for (i = 0; i < total; i++) {
		u8 pl[2] = {0, 0};
		if (cmd_payload2(g_res_cmds[idx], i, pl, NULL))
			pr_info(TAG "variant=%d res150-prep cmd[%u] payload=%02x %02x%s\n",
				variant, i, pl[0], pl[1],
				i == total - 1 ? " wait15" : "");
	}
	return true;
}

static void oc_res150_restore(int variant, u32 refresh)
{
	void *cur = NULL;
	u32 count = 0;
	if (g_res_active < 0)
		return;
	if (!ptr_ok(g_priv_saved) ||
	    !rd(g_priv_saved, 0x1f8 + 8, &count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur, 8) ||
	    cur != g_res_cmds[g_res_active] || count != 21) {
		pr_info(TAG "variant=%d FAIL res150 restore cur=%px count=%u active=%d, keep active for retry, not touching\n",
			variant, cur, count, g_res_active + 45);
		return;
	}
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) =
		g_down_orig_count;
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_down_orig_cmds;
	pr_info(TAG "variant=%d res150 restore refresh=%u type21 -> stock count=%u (was var%d)\n",
		variant, refresh, g_down_orig_count, g_res_active + 45);
	pr_info(TAG "variant=%d WARN res150 restore: same-tier switch does NOT re-send type21/panel_switch, DDIC scan may stay at res150 value; need a REAL tier change (144->150 or 150->144) to flush stock seq (var31 residue lesson)\n",
		variant);
	g_res_active = -1;
}

static void oc_res150_apply(int variant, u32 refresh)
{
	int idx = variant - 45;
	void *cur = NULL;
	u32 count = 0;
	u32 i;
	if (idx < 0 || idx > 3)
		return;
	if (g_down_active >= 0)
		oc_down_restore(variant, refresh);
	if (g_full_active >= 0)
		oc_full_restore(variant, refresh);
	if (g_res_active == idx)
		return;
	if (g_res_active >= 0)
		oc_res150_restore(variant, refresh);
	if (!g_res_ready[idx] &&
	    !res150_prepare_one(g_priv_saved, variant, GFP_ATOMIC)) {
		pr_info(TAG "variant=%d FAIL res150 apply not prepared, stock sent\n",
			variant);
		return;
	}
	if (!rd(g_priv_saved, 0x1f8 + 8, &count, 4) ||
	    !rd(g_priv_saved, 0x1f8 + 0x10, &cur, 8) ||
	    cur != g_down_orig_cmds || count != g_down_orig_count) {
		pr_info(TAG "variant=%d FAIL res150 apply cur=%px count=%u want orig %px/%u, not touching\n",
			variant, cur, count,
			g_down_orig_cmds, g_down_orig_count);
		return;
	}
	*(void *volatile *)((char *)g_priv_saved + 0x1f8 + 0x10) =
		g_res_cmds[idx];
	*(volatile u32 *)((char *)g_priv_saved + 0x1f8 + 8) = 21;
	g_res_active = idx;
	pr_info(TAG "variant=%d res150 apply WHOLE-RES %s refresh=150 type21 count=21 (fe98 cb01 fe00 bc01 fe44 .. 7800 7900 fe00 8a10 0200 f1a3 fe44 .. 7809 79cf fe00 8a10 fbaa-wait15, per-cmd payloads follow)\n",
		variant, res150_name(idx));
	for (i = 0; i < 21; i++) {
		u8 pl[2] = {0, 0};
		if (cmd_payload2(g_res_cmds[idx], i, pl, NULL))
			pr_info(TAG "variant=%d res150 apply cmd[%u] payload=%02x %02x%s\n",
				variant, i, pl[0], pl[1],
				i == 20 ? " wait15" : "");
		else
			pr_info(TAG "variant=%d FAIL res150 apply cmd[%u] payload read\n",
				variant, i);
	}
}

/* ---------------- var39 display-IC + lane diag (read-only) --- */
static struct kprobe kp_nvt_datarate, kp_nvt_fpsinit, kp_phy_timing;
static struct kretprobe krp_nvt_getfps, krp_hostcfg;
static bool diag39_registered[5];
static atomic_t diag39_events = ATOMIC_INIT(0);

static int oc_diag39_args(struct kprobe *p, struct pt_regs *regs)
{
	int variant = atomic_read(&g_variant);
	if (!(variant_features(variant) & F_DIAG39))
		return 0;
	if (atomic_inc_return(&diag39_events) > 1024)
		return 0;
	pr_info(TAG "variant=%d diag39 %s args=%lu %lu %lu %lu pending150=%d\n",
		variant, p->symbol_name, (unsigned long)regs->regs[0],
		(unsigned long)regs->regs[1], (unsigned long)regs->regs[2],
		(unsigned long)regs->regs[3], atomic_read(&pending150));
	return 0;
}

static int oc_diag39_getfps_ret(struct kretprobe_instance *ri,
				struct pt_regs *regs)
{
	int variant = atomic_read(&g_variant);
	if (!(variant_features(variant) & F_DIAG39))
		return 0;
	if (atomic_inc_return(&diag39_events) > 1024)
		return 0;
	pr_info(TAG "variant=%d diag39 nvtchip_get_fps return=%ld pending150=%d (display-IC internal fps)\n",
		variant, (long)regs->regs[0], atomic_read(&pending150));
	return 0;
}

struct hostcfg_inst { void *host; };
static int oc_diag39_hostcfg_entry(struct kretprobe_instance *ri,
				   struct pt_regs *regs)
{
	struct hostcfg_inst *d = (struct hostcfg_inst *)ri->data;
	d->host = (void *)regs->regs[1];
	return 0;
}

static int oc_diag39_hostcfg_ret(struct kretprobe_instance *ri,
				 struct pt_regs *regs)
{
	struct hostcfg_inst *d = (struct hostcfg_inst *)ri->data;
	int variant = atomic_read(&g_variant);
	u64 q[4] = {0, 0, 0, 0};
	int i;
	if (!(variant_features(variant) & F_DIAG39))
		return 0;
	if (atomic_inc_return(&diag39_events) > 1024)
		return 0;
	if (!ptr_ok(d->host)) {
		pr_info(TAG "variant=%d diag39 host_cfg RETURN host=%px not ptr_ok, skipped\n",
			variant, d->host);
		return 0;
	}
	for (i = 0; i < 4; i++)
		rd(d->host, 0x80 + i * 8, &q[i], 8);
	pr_info(TAG "variant=%d diag39 host_cfg RETURN readback +80=%llu +88clk=%llu +90=%llu +98=%llu ret=%ld pending150=%d\n",
		variant, q[0], q[1], q[2], q[3],
		(long)regs->regs[0], atomic_read(&pending150));
	return 0;
}

/* ---------------- set_mode ---------------- */
static int oc_pre(struct kprobe *p, struct pt_regs *regs)
{
	void *display = (void *)regs->regs[0];
	void *mode = (void *)regs->regs[1];
	u8 m[MODE_SIZE];
	int ev = atomic_inc_return(&events);
	int variant = atomic_read(&g_variant);
	unsigned int feat = variant_features(variant);
	u32 refresh;

	if (!rd(mode, 0, m, sizeof(m))) {
		pr_info(TAG "variant=%d FAIL set_mode mode snapshot read mode=%px\n",
			variant, mode);
		goto arm;
	}
	refresh = s32at(m, 0x2c);
	atomic_set(&pending150, refresh == TARGET_REFRESH ? 1 : 0);
	if (refresh != TARGET_REFRESH &&
	    atomic_xchg(&usecase_window, 0) > 0)
		pr_info(TAG "variant=%d nvtchip usecase window cleared at set_mode refresh=%u (leak guard, DS review)\n",
			variant, refresh);
	if (ev <= 512)
		pr_info(TAG "variant=%d set_mode diag refresh=%u res=%ux%u clk=%llu pending150=%d\n",
			variant, refresh, s32at(m, 0), s32at(m, 0x18),
			s64at(m, 0x30), atomic_read(&pending150));
	/* clk fix, every variant (baseline) */
	if (s32at(m, 0) == 1440 && s32at(m, 0x18) == 3168 &&
	    refresh == TARGET_REFRESH && s64at(m, 0x30) == STOCK144_CLK) {
		u64 back = 0;

		*(volatile u64 *)((char *)mode + 0x30) = TARGET_CLK;
		if (rd(mode, 0x30, &back, sizeof(back)) && back == TARGET_CLK)
			pr_info(TAG "variant=%d clk fix refresh=150 clk %llu -> %llu\n",
				variant, STOCK144_CLK, TARGET_CLK);
		else
			pr_info(TAG "variant=%d FAIL clk fix readback=%llu want %llu\n",
				variant, back, TARGET_CLK);
	} else if (refresh == TARGET_REFRESH) {
		pr_info(TAG "variant=%d clk diag refresh=150 clk=%llu (no fix, not stock144 value)\n",
			variant, s64at(m, 0x30));
	}
	/* TE/porch on the mode copy for this switch */
	if (refresh == TARGET_REFRESH && (feat & F_PORCH)) {
		u32 a = s32at(m, 0x1c), b = s32at(m, 0x20), c = s32at(m, 0x24);

		if (a == 8 && b == 8 && c == 8) {
			*(volatile u32 *)((char *)mode + 0x1c) = 4;
			*(volatile u32 *)((char *)mode + 0x20) = 4;
			*(volatile u32 *)((char *)mode + 0x24) = 4;
			pr_info(TAG "variant=%d porch fix refresh=150 mode+1c/20/24 8/8/8 -> 4/4/4 (TE/porch trial, mode copy only)\n",
				variant);
		} else {
			pr_info(TAG "variant=%d FAIL porch values %u/%u/%u want 8/8/8, not touching\n",
				variant, a, b, c);
		}
	}
	if (refresh == TARGET_REFRESH) {
		void *panel = NULL, *vivo = NULL;
		u32 fps454 = 0, v484 = 0;

		if (rd(display, 0x110, &panel, 8) && ptr_ok(panel) &&
		    rd(panel, 0x8e0, &vivo, 8) && ptr_ok(vivo)) {
			rd(vivo, 0x454, &fps454, 4);
			rd(vivo, 0x484, &v484, 4);
		}
		pr_info(TAG "variant=%d set_mode 150 vivo diag vivo454=%u vivo484=%u\n",
			variant, fps454, v484);
	}
	if (ptr_ok(g_priv_saved)) {
		bool want_higher = refresh == TARGET_REFRESH &&
				   (feat & F_HIGHER);
		int after_kind = refresh == TARGET_REFRESH ?
				 oc_after_kind(feat) : -1;
		bool want_after = after_kind >= 0;
		int t22_kind = refresh == TARGET_REFRESH ?
			       oc_type22_kind(feat) : 0;

		/* v25 down: restore unless this switch is its trigger */
		if (!(refresh == 144 && (feat & F_DOWN)))
			oc_down_restore(variant, refresh);
		if (!(refresh == TARGET_REFRESH &&
		      (feat & (F_FULL_CONS | F_FULL_AGGR))))
			oc_full_restore(variant, refresh);
		if (!(refresh == TARGET_REFRESH && (feat & F_RES150)))
			oc_res150_restore(variant, refresh);
		/* restore expanded cmds first so payload scan sees orig */
		if (!want_higher)
			oc_higher_restore(variant, refresh);
		if (!want_after)
			oc_after_restore(variant, refresh);
		if (!t22_kind)
			oc_type22_restore(variant, refresh);
		/* v26: full-prep BEFORE timing_fix rewrites shared 8a
		 * (append already prepared; this is the retry path) */
		if (refresh == TARGET_REFRESH &&
		    (feat & (F_FULL_CONS | F_FULL_AGGR)) &&
		    g_down_active < 0 && g_full_active < 0 &&
		    variant >= 40 && variant <= 43 &&
		    !g_full_ready[variant - 40]) {
			pr_info(TAG "variant=%d full-prep early retry before timing_fix\n",
				variant);
			full_prepare_one(g_priv_saved, variant, GFP_ATOMIC);
		}
		/* repeat set_mode while down/full active: timing_fix
		 * would scan our expanded cmds and rewrite 8a/bc in
		 * own tx_bufs, corrupting isolation; skip fixes */
		if (g_down_active < 0 && g_full_active < 0 &&
		    g_res_active < 0) {
			oc_timing_fix(g_priv_saved, refresh, variant);
			oc_asic_fix(g_priv_saved, refresh, variant);
		} else {
			pr_info(TAG "variant=%d diag repeat set_mode refresh=%u down_active=%d full_active=%d res_active=%d, timing/asic fix skipped (already applied)\n",
				variant, refresh, g_down_active,
				g_full_active, g_res_active);
		}
		if (refresh == 144 && (feat & F_DOWN))
			oc_down_apply(variant, refresh);
		if (refresh == TARGET_REFRESH &&
		    (feat & (F_FULL_CONS | F_FULL_AGGR)))
			oc_full_apply(variant, refresh);
		if (refresh == TARGET_REFRESH && (feat & F_RES150))
			oc_res150_apply(variant, refresh);
		if (want_higher) {
			if (!g_higher_ready) {
				pr_info(TAG "variant=%d higher-prep retry at set_mode 150 (GFP_ATOMIC)\n",
					variant);
				oc_higher_prepare(g_priv_saved, variant,
						  GFP_ATOMIC);
			}
			oc_higher_apply(variant, refresh);
		}
		if (t22_kind) {
			if (!g_t22_ready) {
				pr_info(TAG "variant=%d type22-prep retry at set_mode 150 (GFP_ATOMIC)\n",
					variant);
				oc_type22_prepare(g_priv_saved, variant,
						  GFP_ATOMIC);
			}
			oc_type22_apply(variant, refresh, t22_kind);
		}
		if (want_after) {
			if (!g_after_ready[after_kind]) {
				pr_info(TAG "variant=%d after-prep retry at set_mode 150 (GFP_ATOMIC)\n",
					variant);
				if (!g_t22_ready)
					oc_type22_prepare(g_priv_saved,
							  variant,
							  GFP_ATOMIC);
				oc_after_prepare(g_priv_saved, variant,
						 GFP_ATOMIC);
			}
			oc_after_apply(variant, refresh, after_kind);
		}
		if (refresh == TARGET_REFRESH && (feat & F_INIT_DUMP))
			oc_init_dump(g_priv_saved, variant);
		/* LTPO: apply at 150, restore on any non-150 */
		if (refresh == TARGET_REFRESH && (feat & F_LTPO))
			oc_ltpo_apply(g_vivo_saved, variant, "set_mode");
		else if (g_ltpo_applied)
			oc_ltpo_restore(g_vivo_saved, variant, "set_mode");
		else if (refresh != TARGET_REFRESH && ptr_ok(g_vivo_saved))
			oc_ltpo_capture(g_vivo_saved, variant, "set_mode-non150");
	} else if (refresh == TARGET_REFRESH) {
		pr_info(TAG "variant=%d FAIL set_mode 150 but append not done yet, no payload fixes\n",
			variant);
	}
arm:
	if (!atomic_xchg(&armed, 1)) {
		g_display = display;
		schedule_work(&oc_work);
	}
	return 0;
}

/* ---------------- panel_switch ---------------- */
static int oc_ps_pre(struct kprobe *p, struct pt_regs *regs)
{
	void *panel = (void *)regs->regs[0];
	void *vivo = NULL, *cur = NULL;
	u32 fps454 = 0, refresh = 0, v448 = 0, v44c = 0, v484 = 0;
	u32 h = 0, v = 0;
	int variant = atomic_read(&g_variant);
	unsigned int feat = variant_features(variant);

	if (atomic_inc_return(&ps_events) > 512)
		return 0;
	if (rd(panel, 0x8e0, &vivo, 8) && ptr_ok(vivo)) {
		rd(vivo, 0x454, &fps454, 4);
		rd(vivo, 0x448, &v448, 4);
		rd(vivo, 0x44c, &v44c, 4);
		rd(vivo, 0x484, &v484, 4);
	}
	if (rd(panel, 0x5a0, &cur, 8) && ptr_ok(cur)) {
		rd(cur, 0x2c, &refresh, 4);
		rd(cur, 0, &h, 4);
		rd(cur, 0x18, &v, 4);
	}
	pr_info(TAG "variant=%d panel_switch diag cur_refresh=%u res=%ux%u vivo454=%u vivo484=%u v448=%u v44c=%u pending150=%d\n",
		variant, refresh, h, v, fps454, v484, v448, v44c,
		atomic_read(&pending150));
	if (refresh == TARGET_REFRESH && h == 1440 && v == 3168 &&
	    ptr_ok(vivo)) {
		if (feat & F_484) {
			*(volatile u32 *)((char *)vivo + 0x484) = TARGET_REFRESH;
			pr_info(TAG "variant=%d vivo484 fix panel_switch cur=150 %u -> 150 (nvtchip usecase)\n",
				variant, v484);
		}
		if (feat & F_454) {
			*(volatile u32 *)((char *)vivo + 0x454) = TARGET_REFRESH;
			pr_info(TAG "variant=%d vivo454 fix panel_switch cur=150 %u -> 150 (match timing)\n",
				variant, fps454);
		}
		if (feat & F_LTPO)
			oc_ltpo_apply(vivo, variant, "panel_switch");
	} else if (refresh == TARGET_REFRESH) {
		pr_info(TAG "variant=%d FAIL panel_switch cur=150 res=%ux%u vivo=%px, vivo writes skipped\n",
			variant, h, v, vivo);
	}
	if (refresh != TARGET_REFRESH && g_ltpo_applied)
		oc_ltpo_restore(ptr_ok(vivo) ? vivo : g_vivo_saved,
				variant, "panel_switch");
	/* vivo454/484 on non-150: driver updates them itself
	 * (ro3: 454 follows tier); we log above, do not touch. */
	return 0;
}

/* ---------------- tx diag ---------------- */
static int oc_tx_pre(struct kprobe *p, struct pt_regs *regs)
{
	void *panel = (void *)regs->regs[0];
	u32 type = (u32)regs->regs[1];
	void *cur = NULL, *priv = NULL;
	u32 refresh = 0;
	int variant = atomic_read(&g_variant);

	if (type == 107) {
		int n = atomic_inc_return(&tx107_events);

		if (n == 1 || (n % 128) == 0)
			pr_info(TAG "variant=%d tx_cmd diag type=107 backlight count=%d (count only, no detail)\n",
				variant, n);
		return 0;
	}
	if (rd(panel, 0x5a0, &cur, 8) && ptr_ok(cur)) {
		rd(cur, 0x2c, &refresh, 4);
		rd(cur, 0xe0, &priv, 8);
	}
	if (!(variant_features(variant) & F_INIT_DUMP) &&
	    type != 4 && type != 9 && type != 20 && type != 21 &&
	    type != 22 && type != 130 && type != 132 &&
	    type != 186 && type != 187) {
		int n = atomic_inc_return(&tx_other_events);

		if (n <= 64 || (n % 128) == 0)
			pr_info(TAG "variant=%d tx_cmd diag type=%u cur_refresh=%u other_count=%d\n",
				variant, type, refresh, n);
		return 0;
	}
	if (atomic_inc_return(&tx_events) > 512)
		return 0;
	pr_info(TAG "variant=%d tx_cmd diag type=%u cur_refresh=%u priv=%px saved_priv=%px\n",
		variant, type, refresh, priv, g_priv_saved);
	if (ptr_ok(priv)) {
		unsigned int off = type * 24;
		void *cmds = NULL;
		u32 cnt = 0, state = 0, i;

		rd(priv, off + 4, &state, 4);
		rd(priv, off + 8, &cnt, 4);
		rd(priv, off + 0x10, &cmds, 8);
		pr_info(TAG "variant=%d tx_cmd diag type=%u state=%u count=%u cmds=%px higher_active=%d type22_kind=%d\n",
			variant, type, state, cnt, cmds, g_higher_active,
			g_t22_active_kind);
		if (ptr_ok(cmds) && cnt <= 2000) {
			for (i = 0; i < cnt; i++) {
				void *tx = NULL;
				u64 tl = 0;
				u8 pl[4] = {0};
				size_t rn;

				rd((char *)cmds + i * 64, 8, &tl, 8);
				rd((char *)cmds + i * 64, 0x10, &tx, 8);
				rn = tl < 4 ? (size_t)tl : 4;
				if (ptr_ok(tx) && rn)
					rd(tx, 0, pl, rn);
				if (cnt > 32 && i >= 24 &&
				    !(pl[0] == 0xfe && tl >= 2))
					continue;
				pr_info(TAG "variant=%d tx_cmd diag type=%u cmd[%u] tx_len=%llu payload=%02x %02x %02x %02x\n",
					variant, type, i, tl,
					pl[0], pl[1], pl[2], pl[3]);
			}
		} else {
			pr_info(TAG "variant=%d FAIL tx_cmd type=%u count=%u cmds=%px detail skipped\n",
				variant, type, cnt, cmds);
		}
	}
	return 0;
}

/* ---------------- host_cfg clk ---------------- */
static int oc_dyn_pre(struct kprobe *p, struct pt_regs *regs)
{
	void *host = (void *)regs->regs[1];
	u64 hclk = 0;
	int variant = atomic_read(&g_variant);

	rd(host, 0x88, &hclk, 8);
	pr_info(TAG "variant=%d host_cfg diag clk88=%llu pending150=%d\n",
		variant, hclk, atomic_read(&pending150));
	if (atomic_read(&pending150) && hclk == STOCK144_CLK) {
		*(volatile u64 *)((char *)host + 0x88) = TARGET_CLK;
		pr_info(TAG "variant=%d host_cfg fix clk88 %llu -> %llu\n",
			variant, hclk, TARGET_CLK);
	} else if (atomic_read(&pending150) && hclk != TARGET_CLK) {
		pr_info(TAG "variant=%d FAIL host_cfg clk88=%llu want stock144 or target, not touching\n",
			variant, hclk);
	}
	return 0;
}

/* ---------------- OSC ---------------- */
static int oc_osc_pre(struct kprobe *p, struct pt_regs *regs)
{
	void *panel = (void *)regs->regs[0];
	unsigned long arg = regs->regs[1];
	void *cur = NULL, *vivo = NULL;
	u32 refresh = 0;
	int variant = atomic_read(&g_variant);
	unsigned int feat = variant_features(variant);

	if (atomic_inc_return(&osc_events) > 256)
		return 0;
	if (rd(panel, 0x5a0, &cur, 8) && ptr_ok(cur))
		rd(cur, 0x2c, &refresh, 4);
	rd(panel, 0x8e0, &vivo, 8);
	/* v19 FIX3: v18 required panel == g_panel_saved and the log
	 * showed other-panel every time, so OSC force never ran.
	 * Saved panel comes from display+0x110 at append; the
	 * panel_set_osc arg may be a different struct (vivo layer).
	 * Gate on pending150 + boolean arg instead, log all ptrs
	 * so the log settles which struct this is. Single DSI
	 * panel on this device, no second panel to hit. */
	pr_info(TAG "variant=%d osc diag arg=%lu panel=%px saved_panel=%px panel_vivo=%px saved_vivo=%px cur_refresh=%u pending150=%d\n",
		variant, arg, panel, g_panel_saved, vivo, g_vivo_saved,
		refresh, atomic_read(&pending150));
	if (atomic_read(&pending150) && (feat & F_OSC)) {
		if (arg > 1) {
			pr_info(TAG "variant=%d FAIL osc pending150 arg=%lu not boolean 0/1, not touching\n",
				variant, arg);
		} else if (arg != 1) {
			regs->regs[1] = 1;
			pr_info(TAG "variant=%d osc fix pending150 arg %lu -> 1 (panel match gate removed v19)\n",
				variant, arg);
		} else {
			pr_info(TAG "variant=%d osc diag pending150 arg already 1\n",
				variant);
		}
	}
	return 0;
}


/* ---------------- nvtchip (variants 2/3/4/12/14) ----------------
 * RE (stock kos, 2026-12-26):
 * dsi_panel_switch calls nvtchip_fps_notify(vivo+0x484) after
 * timing21+OSC; that is a thin wrapper to vis_fps_notify which
 * only stores the fps value, no clamp/usecase mapping.
 * nvtchip_notify_fps_by_mipicmd(panel) is called earlier in
 * panel_switch; it reads cur refresh from panel+0x5a0+0x2c and
 * gates the whole ASIC cmd send on nvtchip_get_usecase_id()==1,
 * otherwise it only updates pre_refresh_rate and returns.
 * get_usecase_id returns the vis CurrentUsecaseID global.
 * Diag is always on (all variants, capped) so one log settles
 * arg/usecase values; writes only under variant features. */
static int oc_nvt_fps_pre(struct kprobe *p, struct pt_regs *regs)
{
	unsigned long arg = regs->regs[0];
	int variant = atomic_read(&g_variant);
	unsigned int feat = variant_features(variant);

	if (atomic_inc_return(&nvt_events) > 512)
		return 0;
	pr_info(TAG "variant=%d nvtchip fps_notify diag arg=%lu pending150=%d\n",
		variant, arg, atomic_read(&pending150));
	if (atomic_read(&pending150) && (feat & F_NVT_ARG)) {
		if (arg != TARGET_REFRESH) {
			regs->regs[0] = TARGET_REFRESH;
			pr_info(TAG "variant=%d nvtchip fps_notify fix pending150 arg %lu -> 150\n",
				variant, arg);
		} else {
			pr_info(TAG "variant=%d nvtchip fps_notify diag pending150 arg already 150\n",
				variant);
		}
	}
	return 0;
}

static int oc_nvt_mipi_pre(struct kprobe *p, struct pt_regs *regs)
{
	void *panel = (void *)regs->regs[0];
	void *cur = NULL, *vivo = NULL;
	u32 refresh = 0, fps454 = 0, v484 = 0;
	int variant = atomic_read(&g_variant);

	if (rd(panel, 0x5a0, &cur, 8) && ptr_ok(cur))
		rd(cur, 0x2c, &refresh, 4);
	if (rd(panel, 0x8e0, &vivo, 8) && ptr_ok(vivo)) {
		rd(vivo, 0x454, &fps454, 4);
		rd(vivo, 0x484, &v484, 4);
	}
	if (atomic_inc_return(&nvt_events) <= 512)
		pr_info(TAG "variant=%d nvtchip mipicmd diag panel=%px saved=%px cur_refresh=%u vivo454=%u vivo484=%u pending150=%d usecase_window=%d\n",
			variant, panel, g_panel_saved, refresh, fps454,
			v484, atomic_read(&pending150),
			atomic_read(&usecase_window));
	return 0;
}

/* v19 FIX2: arm the force window for the whole mipicmd call.
 * No panel-pointer / cur_refresh gate (v18 OSC lesson: pointer
 * equality can silently never match); pending150 + variant
 * feature is the gate, diag above logs the pointers. */
static int oc_nvt_mipi_entry(struct kretprobe_instance *ri,
			     struct pt_regs *regs)
{
	int *armed = (int *)ri->data;
	int variant = atomic_read(&g_variant);
	unsigned int feat = variant_features(variant);

	*armed = 0;
	if ((feat & F_NVT_USECASE) &&
	    (atomic_read(&pending150) || variant == 37 ||
	     variant == 38)) {
		*armed = 1;
		pr_info(TAG "variant=%d nvtchip usecase force window open depth=%d (ALL get_usecase_id returns inside this mipicmd forced to 1)\n",
			variant, atomic_inc_return(&usecase_window));
	}
	return 0;
}

static int oc_usecase_ret(struct kretprobe_instance *ri,
			  struct pt_regs *regs)
{
	long ret = (long)regs->regs[0];
	int variant = atomic_read(&g_variant);

	if (atomic_read(&usecase_window) > 0 && ret >= 0) {
		int n = atomic_inc_return(&usecase_forced_events);

		if (ret != 1) {
			regs->regs[0] = 1;
			pr_info(TAG "variant=%d nvtchip get_usecase_id fix return %ld -> 1 (mipicmd window depth=%d forced_total=%d)\n",
				variant, ret,
				atomic_read(&usecase_window), n);
		} else {
			pr_info(TAG "variant=%d nvtchip get_usecase_id diag return=1 already (ASIC gate open, window depth=%d forced_total=%d)\n",
				variant, atomic_read(&usecase_window), n);
		}
		return 0;
	}
	if (atomic_inc_return(&usecase_events) <= 128)
		pr_info(TAG "variant=%d nvtchip get_usecase_id diag return=%ld pending150=%d (outside window, not forced)\n",
			variant, ret, atomic_read(&pending150));
	return 0;
}

/* closes exactly the window this mipicmd call opened (per-
 * instance armed flag), so unrelated get_usecase_id callers
 * outside mipicmd are never forced. */
static int oc_nvt_mipi_ret(struct kretprobe_instance *ri,
			   struct pt_regs *regs)
{
	int *armed = (int *)ri->data;
	int variant = atomic_read(&g_variant);

	if (*armed) {
		*armed = 0;
		pr_info(TAG "variant=%d nvtchip usecase force window close depth=%d forced_total=%d\n",
			variant, atomic_dec_return(&usecase_window),
			atomic_read(&usecase_forced_events));
	}
	return 0;
}

static int __init oc_init(void)
{
	int ret;
	int variant = atomic_read(&g_variant);

	INIT_WORK(&oc_work, oc_do_append);
	kp_set_mode.symbol_name = "dsi_display_set_mode";
	kp_set_mode.pre_handler = oc_pre;
	ret = register_kprobe(&kp_set_mode);
	if (ret) {
		pr_info(TAG "variant=%d FAIL register set_mode kprobe ret=%d\n",
			variant, ret);
		return ret;
	}
	kp_panel_switch.symbol_name = "dsi_panel_switch";
	kp_panel_switch.pre_handler = oc_ps_pre;
	ret = register_kprobe(&kp_panel_switch);
	if (ret)
		pr_info(TAG "variant=%d WARN panel_switch kprobe ret=%d (panel_switch writes unavailable)\n",
			variant, ret);
	else
		ps_registered = true;
	kp_tx.symbol_name = "dsi_panel_tx_cmd_set";
	kp_tx.pre_handler = oc_tx_pre;
	ret = register_kprobe(&kp_tx);
	if (ret)
		pr_info(TAG "variant=%d WARN tx_cmd kprobe ret=%d\n", variant, ret);
	else
		tx_registered = true;
	kp_dyn_clk.symbol_name = "dsi_ctrl_update_host_config";
	kp_dyn_clk.pre_handler = oc_dyn_pre;
	ret = register_kprobe(&kp_dyn_clk);
	if (ret)
		pr_info(TAG "variant=%d WARN host_cfg kprobe ret=%d\n", variant, ret);
	else
		dyn_registered = true;
	kp_nvt_fps.symbol_name = "nvtchip_fps_notify";
	kp_nvt_fps.pre_handler = oc_nvt_fps_pre;
	ret = register_kprobe(&kp_nvt_fps);
	if (ret)
		pr_info(TAG "variant=%d WARN nvtchip_fps_notify kprobe ret=%d (nvtchip arg diag/force unavailable)\n",
			variant, ret);
	else
		nvt_fps_registered = true;
	kp_nvt_mipi.symbol_name = "nvtchip_notify_fps_by_mipicmd";
	kp_nvt_mipi.pre_handler = oc_nvt_mipi_pre;
	ret = register_kprobe(&kp_nvt_mipi);
	if (ret)
		pr_info(TAG "variant=%d WARN nvtchip_notify_fps_by_mipicmd kprobe ret=%d (nvtchip mipicmd diag/usecase arm unavailable)\n",
			variant, ret);
	else
		nvt_mipi_registered = true;
	krp_usecase.kp.symbol_name = "nvtchip_get_usecase_id";
	krp_usecase.handler = oc_usecase_ret;
	krp_usecase.maxactive = 64;
	ret = register_kretprobe(&krp_usecase);
	if (ret)
		pr_info(TAG "variant=%d WARN nvtchip_get_usecase_id kretprobe ret=%d (usecase diag/force unavailable)\n",
			variant, ret);
	else
		usecase_registered = true;
	krp_mipi.kp.symbol_name = "nvtchip_notify_fps_by_mipicmd";
	krp_mipi.handler = oc_nvt_mipi_ret;
	krp_mipi.entry_handler = oc_nvt_mipi_entry;
	krp_mipi.data_size = sizeof(int);
	krp_mipi.maxactive = 64;
	ret = register_kretprobe(&krp_mipi);
	if (ret)
		pr_info(TAG "variant=%d WARN mipicmd kretprobe ret=%d (usecase force window not auto-cleared)\n",
			variant, ret);
	else
		mipi_ret_registered = true;
	kp_osc.symbol_name = "panel_set_osc";
	kp_osc.pre_handler = oc_osc_pre;
	ret = register_kprobe(&kp_osc);
	if (ret)
		pr_info(TAG "variant=%d WARN panel_set_osc kprobe ret=%d (OSC variant unavailable)\n",
			variant, ret);
	else
		osc_registered = true;
	kp_nvt_datarate.symbol_name = "nvtchip_data_rate_notify";
	kp_nvt_datarate.pre_handler = oc_diag39_args;
	diag39_registered[0] = !register_kprobe(&kp_nvt_datarate);
	kp_nvt_fpsinit.symbol_name = "nvtchip_fps_init";
	kp_nvt_fpsinit.pre_handler = oc_diag39_args;
	diag39_registered[1] = !register_kprobe(&kp_nvt_fpsinit);
	kp_phy_timing.symbol_name = "dsi_phy_set_timing_params";
	kp_phy_timing.pre_handler = oc_diag39_args;
	diag39_registered[2] = !register_kprobe(&kp_phy_timing);
	krp_nvt_getfps.kp.symbol_name = "nvtchip_get_fps";
	krp_nvt_getfps.handler = oc_diag39_getfps_ret;
	krp_nvt_getfps.maxactive = 64;
	diag39_registered[3] = !register_kretprobe(&krp_nvt_getfps);
	krp_hostcfg.kp.symbol_name = "dsi_ctrl_update_host_config";
	krp_hostcfg.handler = oc_diag39_hostcfg_ret;
	krp_hostcfg.entry_handler = oc_diag39_hostcfg_entry;
	krp_hostcfg.data_size = sizeof(struct hostcfg_inst);
	krp_hostcfg.maxactive = 64;
	diag39_registered[4] = !register_kretprobe(&krp_hostcfg);
	pr_info(TAG "variant=%d diag39 probes datarate=%d fpsinit=%d phy=%d getfps=%d hostcfg_ret=%d (read-only, var39 only logs)\n",
		variant, diag39_registered[0], diag39_registered[1],
		diag39_registered[2], diag39_registered[3],
		diag39_registered[4]);
	pr_info(TAG "variant=%d armed multi-variant 0..48 default 0=baseline, var45/46 whole-res150 cons/aggr commit count21 FIRST, var47/48 zeroing control if 45/46 negative, var33/35/37 DOWN subgroups at system144 (trigger 120 then 144, measure fps/TE), var42/43/44 retained (v26 truly emitted still 144), var39/24/20/27 retained, var40/41 full 8a0f RISK last untested. Switch tier once to trigger append. Panel firmware cap cannot be a variant.\n",
		variant);
	return 0;
}

static void __exit oc_exit(void)
{
	int variant = atomic_read(&g_variant);

	atomic_set(&usecase_window, 0);
	if (diag39_registered[4])
		unregister_kretprobe(&krp_hostcfg);
	if (diag39_registered[3])
		unregister_kretprobe(&krp_nvt_getfps);
	if (diag39_registered[2])
		unregister_kprobe(&kp_phy_timing);
	if (diag39_registered[1])
		unregister_kprobe(&kp_nvt_fpsinit);
	if (diag39_registered[0])
		unregister_kprobe(&kp_nvt_datarate);
	if (mipi_ret_registered)
		unregister_kretprobe(&krp_mipi);
	if (usecase_registered)
		unregister_kretprobe(&krp_usecase);
	if (nvt_mipi_registered)
		unregister_kprobe(&kp_nvt_mipi);
	if (nvt_fps_registered)
		unregister_kprobe(&kp_nvt_fps);
	if (osc_registered)
		unregister_kprobe(&kp_osc);
	if (tx_registered)
		unregister_kprobe(&kp_tx);
	if (dyn_registered)
		unregister_kprobe(&kp_dyn_clk);
	if (ps_registered)
		unregister_kprobe(&kp_panel_switch);
	unregister_kprobe(&kp_set_mode);
	cancel_work_sync(&oc_work);
	/* best-effort stock restore so rmmod leaves no residue;
	 * appended 150 mode itself stays until reboot. */
	if (ptr_ok(g_priv_saved)) {
		oc_res150_restore(variant, 0);
		oc_full_restore(variant, 0);
		oc_down_restore(variant, 0);
		oc_type22_restore(variant, 0);
		oc_after_restore(variant, 0);
		oc_higher_restore(variant, 0);
		oc_timing_fix(g_priv_saved, 0, variant);
		oc_asic_fix(g_priv_saved, 0, variant);
	}
	if (g_ltpo_applied)
		oc_ltpo_restore(g_vivo_saved, variant, "exit");
	pr_info(TAG "variant=%d unloaded (appended 150 mode stays until reboot, payloads restored to stock)\n",
		variant);
}

module_init(oc_init);
module_exit(oc_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("ener / nailong");
MODULE_DESCRIPTION("vivo V2408A 150Hz multi-variant trial, memory only");
