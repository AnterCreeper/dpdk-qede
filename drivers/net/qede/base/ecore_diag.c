/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright(c) 2026 SiliconAIO debugging work
 *
 * 见 qede_diag.h 的背景说明。
 *
 * 寄存器地址与位名来源: drivers/net/qede/base/ecore_attn_values.h
 * (BB B0 revision, 即 QL45xxx B0 芯片)
 *
 * 被动模式已验证有效: 抓到 tcm_fi_desc_input_violate, 定位到 chain page
 * 未清零 (rte_memzone_reserve_aligned 不保证清零, 而内核
 * dma_alloc_coherent 保证)。
 *
 * 主动模式用于固件已挂死、不再产生 attention 的场景。
 */

#include "ecore_diag.h"

#ifdef ECORE_DIAG

#include "ecore_hw.h"
#include "ecore_int.h"

/* ------------------------------------------------------------------ TCM */
/* To-CoMpletion: TX 完成引擎 */
static const struct ecore_diag_attn_reg ecore_diag_tcm_regs[3] = {
	{ "tcm_int0", 0x1180180, 0x1180184,  8,  0 },
	{ "tcm_int1", 0x1180190, 0x1180194, 32,  8 },
	{ "tcm_int2", 0x11801a0, 0x11801a4,  1, 40 },
};

static const char * const ecore_diag_tcm_desc[41] = {
	"tcm_address_error",
	"tcm_is_storm_ovfl_err",
	"tcm_is_storm_under_err",
	"tcm_is_tsdm_ovfl_err",
	"tcm_is_tsdm_under_err",
	"tcm_is_msem_ovfl_err",
	"tcm_is_msem_under_err",
	"tcm_is_ysem_ovfl_err",
	"tcm_is_ysem_under_err",
	"tcm_is_dorq_ovfl_err",
	"tcm_is_dorq_under_err",
	"tcm_is_pbf_ovfl_err",
	"tcm_is_pbf_under_err",
	"tcm_is_prs_ovfl_err",
	"tcm_is_prs_under_err",
	"tcm_is_tm_ovfl_err",
	"tcm_is_tm_under_err",
	"tcm_is_qm_p_ovfl_err",
	"tcm_is_qm_p_under_err",
	"tcm_is_qm_s_ovfl_err",
	"tcm_is_qm_s_under_err",
	"tcm_is_grc_ovfl_err0",
	"tcm_is_grc_under_err0",
	"tcm_is_grc_ovfl_err1",
	"tcm_is_grc_under_err1",
	"tcm_is_grc_ovfl_err2",
	"tcm_is_grc_under_err2",
	"tcm_is_grc_ovfl_err3",
	"tcm_is_grc_under_err3",
	"tcm_in_prcs_tbl_ovfl",
	"tcm_agg_con_data_buf_ovfl",
	"tcm_agg_con_cmd_buf_ovfl",
	"tcm_sm_con_data_buf_ovfl",
	"tcm_sm_con_cmd_buf_ovfl",
	"tcm_agg_task_data_buf_ovfl",
	"tcm_agg_task_cmd_buf_ovfl",
	"tcm_sm_task_data_buf_ovfl",
	"tcm_sm_task_cmd_buf_ovfl",
	"tcm_fi_desc_input_violate",
	"tcm_se_desc_input_violate",
	"tcm_qmreg_more4",
};

/* ------------------------------------------------------------------- QM */
/* Queue Manager: 队列管理器, TX 物理队列的归属者 */
static const struct ecore_diag_attn_reg ecore_diag_qm_regs[1] = {
	{ "qm_int0", 0x2f0180, 0x2f0184, 22, 0 },
};

static const char * const ecore_diag_qm_desc[22] = {
	"qm_address_error",
	"qm_ovf_err_tx",
	"qm_ovf_err_other",
	"qm_pf_usg_cnt_err",
	"qm_vf_usg_cnt_err",
	"qm_voq_crd_inc_err",
	"qm_voq_crd_dec_err",
	"qm_byte_crd_inc_err",
	"qm_byte_crd_dec_err",
	"qm_err_incdec_rlglblcrd",
	"qm_err_incdec_rlpfcrd",
	"qm_err_incdec_wfqpfcrd",
	"qm_err_incdec_wfqvpcrd",
	"qm_err_incdec_voqlinecrd",
	"qm_err_incdec_voqbytecrd",
	"qm_fifos_error",
	"qm_qm_rl_dc_exp_pf_controller_pop_error",
	"qm_qm_rl_dc_exp_pf_controller_push_error",
	"qm_qm_rl_dc_rf_req_controller_pop_error",
	"qm_qm_rl_dc_rf_req_controller_push_error",
	"qm_qm_rl_dc_rf_res_controller_pop_error",
	"qm_qm_rl_dc_rf_res_controller_push_error",
};

/* ----------------------------------------------------------------- DORQ */
/* Doorbell Queue: 接收并分发 driver 的 doorbell。
 * dorq_db_drop 直接表示 doorbell 被丢弃 —— 与 "ramrod is stuck" 高度相关。
 */
static const struct ecore_diag_attn_reg ecore_diag_dorq_regs[1] = {
	{ "dorq_int0", 0x100180, 0x100184, 9, 0 },
};

static const char * const ecore_diag_dorq_desc[9] = {
	"dorq_address_error",
	"dorq_db_drop",
	"dorq_dorq_fifo_ovfl_err",
	"dorq_dorq_fifo_afull",
	"dorq_cfc_byp_validation_err",
	"dorq_cfc_ld_resp_err",
	"dorq_xcm_done_cnt_err",
	"dorq_cfc_ld_req_fifo_ovfl_err",
	"dorq_cfc_ld_req_fifo_under_err",
};

/* ------------------------------------------------------------------- TM */
/* Traffic Manager */
static const struct ecore_diag_attn_reg ecore_diag_tm_regs[2] = {
	{ "tm_int0", 0x2c0180, 0x2c0184, 32,  0 },
	{ "tm_int1", 0x2c0190, 0x2c0194, 11, 32 },
};

static const char * const ecore_diag_tm_desc[43] = {
	"tm_address_error",
	"tm_ovf_err",
	"tm_tm_fifo_ovfl_err",
	"tm_tm_fifo_afull_err",
	"tm_stall_pbf_rcv_0",
	"tm_stall_pbf_rcv_1",
	"tm_stall_pbf_snd_0",
	"tm_stall_pbf_snd_1",
	"tm_stall_eop_rcv_0",
	"tm_stall_eop_rcv_1",
	"tm_stall_eop_snd_0",
	"tm_stall_eop_snd_1",
	"tm_stall_wr_crdt_rcv_0",
	"tm_stall_wr_crdt_rcv_1",
	"tm_stall_wr_crdt_snd_0",
	"tm_stall_wr_crdt_snd_1",
	"tm_stall_gte_rdy_rcv_0",
	"tm_stall_gte_rdy_rcv_1",
	"tm_stall_gte_rdy_snd_0",
	"tm_stall_gte_rdy_snd_1",
	"tm_stall_cfc_rcv_0",
	"tm_stall_cfc_rcv_1",
	"tm_stall_cfc_snd_0",
	"tm_stall_cfc_snd_1",
	"tm_stall_xcm_rdy_0",
	"tm_stall_xcm_rdy_1",
	"tm_stall_xcm_rdy_2",
	"tm_stall_xcm_rdy_3",
	"tm_pf_usg_cnt_err",
	"tm_vf_usg_cnt_err",
	"tm_qm_rd_tsk_cnt_err",
	"tm_qm_wr_tsk_cnt_err",
	/* tm_int1 (idx 32..42) */
	"tm_lb_voq_credit_overflow",
	"tm_lb_voq_credit_underflow",
	"tm_voq_credit_overflow",
	"tm_voq_credit_underflow",
	"tm_pbf_credit_overflow",
	"tm_pbf_credit_underflow",
	"tm_pbf_tc_credit_overflow",
	"tm_pbf_tc_credit_underflow",
	"tm_pbf_vport_credit_overflow",
};

/* ------------------------------------------------------------------ PBF */
/* Packet Buffer FIFO */
static const struct ecore_diag_attn_reg ecore_diag_pbf_regs[1] = {
	{ "pbf_int0", 0xd80180, 0xd80184, 1, 0 },
};

static const char * const ecore_diag_pbf_desc[1] = {
	"pbf_address_error",
};

/* ------------------------------------------------------------------ SRC */
static const struct ecore_diag_attn_reg ecore_diag_src_regs[1] = {
	{ "src_int0", 0x2381d8, 0x2381e4, 1, 0 },
};

static const char * const ecore_diag_src_desc[1] = {
	"src_address_error",
};

/* ------------------------------------------------------------------ PRS */
/* Parser */
static const struct ecore_diag_attn_reg ecore_diag_prs_regs[1] = {
	{ "prs_int0", 0x1f0040, 0x1f0044, 2, 0 },
};

static const char * const ecore_diag_prs_desc[2] = {
	"prs_address_error",
	"prs_lcid_validation_err",
};

/* ------------------------------------------------------------- 实现 */

void ecore_diag_dump_attn(struct ecore_hwfn *p_hwfn,
			 const char *block,
			 const struct ecore_diag_attn_reg *regs,
			 u8 num_regs,
			 const char * const *desc,
			 u8 num_desc)
{
	u8 r, b;

	for (r = 0; r < num_regs; r++) {
		u32 sts, mask;

		sts = ecore_rd(p_hwfn, p_hwfn->p_dpc_ptt, regs[r].sts_addr);
		mask = ecore_rd(p_hwfn, p_hwfn->p_dpc_ptt, regs[r].mask_addr);

		/* 只在有非零状态或需要完整基线时打印 */
		if (!sts && !mask)
			continue;

		DP_ERR(p_hwfn,
		       "ATTN %s %s sts=0x%08x mask=0x%08x addr=0x%x\n",
		       block, regs[r].name, sts, mask, regs[r].sts_addr);

		if (!sts)
			continue;

		for (b = 0; b < regs[r].num_bits; b++) {
			u8 idx;

			if (!(sts & (1u << b)))
				continue;
			idx = regs[r].bit_base + b;
			DP_ERR(p_hwfn,
			       "ATTN %s >>> bit %u (idx %u) = %s\n",
			       block, b, idx,
			       (desc && idx < num_desc) ? desc[idx] : "?");
		}
	}
}

/* 被动模式: attention 触发时按 block 名分发 */
void ecore_diag_attn(struct ecore_hwfn *p_hwfn, const char *p_bit_name)
{
	if (strcmp(p_bit_name, "TCM") == 0)
		ecore_diag_dump_attn(p_hwfn, "TCM", ecore_diag_tcm_regs, 3,
				    ecore_diag_tcm_desc, 41);
	else if (strcmp(p_bit_name, "QM") == 0)
		ecore_diag_dump_attn(p_hwfn, "QM", ecore_diag_qm_regs, 1,
				    ecore_diag_qm_desc, 22);
	else if (strcmp(p_bit_name, "DORQ") == 0)
		ecore_diag_dump_attn(p_hwfn, "DORQ", ecore_diag_dorq_regs, 1,
				    ecore_diag_dorq_desc, 9);
}

/* 主动模式: 固件挂死后可能不再产生 attention, 必须主动扫。
 * 覆盖 TX 数据路径: 描述符取用 (TCM) -> doorbell 分发 (DORQ) ->
 * 队列调度 (QM) -> 流量整形 (TM) -> 缓冲 (PBF) -> 解析 (PRS/SRC)
 */
void ecore_diag_scan_all(struct ecore_hwfn *p_hwfn, const char *reason)
{
	u32 a, b;

	DP_ERR(p_hwfn, "ATTN-SCAN begin (%s)\n", reason ? reason : "?");

	/* TCM 内部信号寄存器组 (qed_dbg_hsi.h:2374 起)。
	 * 编码: 高字节=个数, 低 24 位=GRC 基址 (相对 TCM block base)。
	 * TCM BAR base = 0x1180000。
	 */
	/* NOTE: a full 0x1180000..0x1181000 sweep was tried here to hunt for
	 * the address latched by tcm_address_error. It read 331 non-zero
	 * registers and the FW stopped responding afterwards, so the sweep
	 * is deliberately not done any more. Only the documented attention
	 * status registers above are read.
	 */

	/* 地址歧义验证: ecore_attn_values.h 与 qed_dbg_hsi.h 给出两组
	 * 不同的 TCM 中断状态寄存器偏移 (0x190 vs 0x64)。同时读, 看哪组
	 * 真正反映 fi_desc_input_violate。
	 */
	a = ecore_rd(p_hwfn, p_hwfn->p_dpc_ptt, 0x1180190);
	b = ecore_rd(p_hwfn, p_hwfn->p_dpc_ptt, 0x1180064);
	DP_ERR(p_hwfn,
	       "ATTN-ADDR tcm sts@0x190=0x%08x  sts@0x64=0x%08x  "
	       "fi_dbgbus@0x19b=0x%08x  se@0x19c=0x%08x\n",
	       a, b,
	       ecore_rd(p_hwfn, p_hwfn->p_dpc_ptt, 0x118019b),
	       ecore_rd(p_hwfn, p_hwfn->p_dpc_ptt, 0x118019c));

	ecore_diag_dump_attn(p_hwfn, "TCM", ecore_diag_tcm_regs, 3,
			    ecore_diag_tcm_desc, 41);
	ecore_diag_dump_attn(p_hwfn, "DORQ", ecore_diag_dorq_regs, 1,
			    ecore_diag_dorq_desc, 9);
	ecore_diag_dump_attn(p_hwfn, "QM", ecore_diag_qm_regs, 1,
			    ecore_diag_qm_desc, 22);
	ecore_diag_dump_attn(p_hwfn, "TM", ecore_diag_tm_regs, 2,
			    ecore_diag_tm_desc, 43);
	ecore_diag_dump_attn(p_hwfn, "PBF", ecore_diag_pbf_regs, 1,
			    ecore_diag_pbf_desc, 1);
	ecore_diag_dump_attn(p_hwfn, "SRC", ecore_diag_src_regs, 1,
			    ecore_diag_src_desc, 1);
	ecore_diag_dump_attn(p_hwfn, "PRS", ecore_diag_prs_regs, 1,
			    ecore_diag_prs_desc, 2);

	DP_ERR(p_hwfn, "ATTN-SCAN end\n");
}

#endif /* ECORE_DIAG */
