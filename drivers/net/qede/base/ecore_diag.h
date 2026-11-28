/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright(c) 2026 SiliconAIO debugging work
 *
 * ecore 层诊断辅助 — 恢复上游 DPDK 侧被掏空的 attention 取证能力。
 *
 * 背景: 内核 qed 驱动有三处 attention 取证能力, DPDK 移植时全部缺失:
 *   1. qed_int_attn_print()  -> ecore_int_attn_print() 是 @DPDK 空实现
 *   2. qed_dbg_read_attn()   -> 整套 debug tools 未移植 (无 .c 文件)
 *   3. qede_get_regs() 全量 dump -> 走 DMAE, 失败时会打死 MFW
 * 结果: attention 触发时只能看到 "Fatal attention", 拿不到具体位。
 *
 * 本文件用 ecore_attn_values.h 里已有的寄存器地址表直接读 attention
 * 状态寄存器, 不依赖 debug tools, 不走 DMAE, 也不依赖 PMD 层任何头文件
 * (base/ 是独立静态库, 不得 include drivers/net/qede/*.h)。
 *
 * 两种模式:
 *   ecore_diag_attn()      - attention 触发时被动读取
 *                            (已验证抓到 tcm_fi_desc_input_violate)
 *   ecore_diag_scan_all()  - 主动扫描 TX 路径所有 block。固件挂死后可能
 *                            不再产生 attention, 必须主动扫。
 *
 * 编译: 默认关闭 (空 TU)。开启加 -DECORE_DIAG。
 */

#ifndef __ECORE_DIAG_H__
#define __ECORE_DIAG_H__

/* bcm_osal.h must come first: it pulls in the DPDK base headers that
 * define u8/u16/u32, which common_hsi.h (via ecore.h) relies on.
 * Same order as ecore_int.c / ecore_spq.c.
 */
#include "bcm_osal.h"
#include "ecore.h"

#ifdef ECORE_DIAG

struct ecore_diag_attn_reg {
	const char *name;
	u32 sts_addr;	/* attention status 寄存器 */
	u32 mask_addr;	/* attention mask 寄存器 */
	u8 num_bits;	/* 本寄存器有效位数 */
	u8 bit_base;	/* 本寄存器 bit0 对应的全局 attention index */
};

void ecore_diag_dump_attn(struct ecore_hwfn *p_hwfn,
			  const char *block,
			  const struct ecore_diag_attn_reg *regs,
			  u8 num_regs,
			  const char * const *desc,
			  u8 num_desc);

/* 被动模式: 在 ecore_int_deassertion_aeu_bit() 里按 block 名分发 */
void ecore_diag_attn(struct ecore_hwfn *p_hwfn, const char *p_bit_name);

/* 主动模式: 固件挂死后不再产生 attention 时用 */
void ecore_diag_scan_all(struct ecore_hwfn *p_hwfn, const char *reason);

#else /* !ECORE_DIAG */

static OSAL_INLINE void ecore_diag_attn(struct ecore_hwfn *p_hwfn,
					const char *p_bit_name)
{
	(void)p_hwfn;
	(void)p_bit_name;
}

static OSAL_INLINE void ecore_diag_scan_all(struct ecore_hwfn *p_hwfn,
					    const char *reason)
{
	(void)p_hwfn;
	(void)reason;
}

#endif /* ECORE_DIAG */

#endif /* __ECORE_DIAG_H__ */
