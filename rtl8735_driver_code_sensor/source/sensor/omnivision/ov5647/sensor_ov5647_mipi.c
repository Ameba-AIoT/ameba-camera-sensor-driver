/*
 * Realtek Semiconductor Corp.
 * Copyright (C) 2026 TiewYenHuei <TiewYenHuei@realtek-sg.com>
 */

#include <stdio.h>
#include <sensor_entry.h>
#include "rts_isp_sensor_lib.h"

#define SUPPORTED_ISP_NUM 1
#define RTS_ISP_HDR_CHAN_MAX 2
#define ARRAY_SIZE(array) (sizeof(array) / sizeof(array[0]))
#define abs(x) ((x) >= 0 ? (x) : -(x))

struct fps_info {
	float fps;
	uint32_t hts;
	uint32_t clk;
};

struct ov5647_status {
	enum rts_isp_sensor_hdr_mode hdr;
	int min_vts;
	float exp_step;
	float last_exposure;
	int num;
	struct rts_isp_i2c_reg regs1[3];
};

struct ov5647_gain_config {
	uint8_t regValue;
	uint16_t gainValue;
};

static struct ov5647_status g_status[SUPPORTED_ISP_NUM] = {[0].hdr = LINEAR_MODE};

static const struct fps_info g_ov5647_fps_info_asic[] = {
	{15.0f, 2766, 87500000},
};

static struct rts_isp_i2c_reg g_ov5647_i2c_init_regs_asic[] = {
	// Reset
	{0x0100, 0x00},
	{0x0103, 0x01},
	{0x3034, 0x1a}, {0x3035, 0x21},										// SC_CMNN_PLL_CTRL 0/1
	{0x3036, 0x6a}, 													// SC_CMMN_PLL_MULTIPLIER
	{0x303c, 0x11},														// SC_CMMN_PLLS_CTRL2L
	{0x3106, 0xf5},														// SRB CTRL
	{0x3827, 0xec},														// SysTiming reg DEBUG MODE 0x3822~3834
	{0x370c, 0x03},														// 0x3700~373A AEG/AGC Analog Ctrl Registers
	{0x5000, 0x0f}, {0x5001, 0xff}, {0x5002, 0x40}, {0x5003, 0x08},  	// ISP CTRL 00/01/02/03
	{0x5a00, 0x08},														// DIGC_CTRL0
	{0x3016, 0x08}, {0x3017, 0xe0},										// SC_CMMN_MIPI_PHY
	{0x3018, 0x44},														// SC_CMMN_MIPI_SC_CTR
	{0x301c, 0xf8},														// SysControl DEBUG MODE
	{0x301d, 0xf0},														// 0x301A ~ 3020 Debug Mode
	{0x3a18, 0x00}, {0x3a19, 0xf8},										// AEC GAIN CEILING
	{0x3c01, 0x80},														// 50/60 Hz Detection CTRL01
	{0x3b07, 0x0c},														// STROBE_FREX_MODE_SEL
	{0x300e, 0x08},														// ???
	{0x3821, 0x06}, {0x3820, 0x00},  							 		// TIMING_TC_REG 21/20
	{0x3630, 0x2e}, {0x3632, 0xe2}, {0x3633, 0x23}, {0x3634, 0x44}, 	// ANALOG_CTRL
	{0x3620, 0x64}, {0x3621, 0xe0}, {0x3600, 0x37},				 		// 0x3600~3637
	{0x3704, 0xa0}, {0x3703, 0x5a}, {0x3715, 0x78}, {0x3717, 0x01}, 	// ANALOG_CTRL
	{0x3731, 0x02}, {0x370b, 0x60}, {0x3705, 0x1a},				 		// 0x3700~373A
	{0x3f05, 0x02}, {0x3f06, 0x10}, {0x3f01, 0x0a},
	{0x3a08, 0x01}, {0x3a09, 0x28}, 									// B50 STEP (Band step size of 50Hz)
	{0x3a0a, 0x00}, {0x3a0b, 0xf6}, 									// B60 STEP (Band step size of 60Hz)
	{0x3a0d, 0x08}, 				 									// B60 MAX (Max band step number of 60Hz)
	{0x3a0e, 0x06}, 				 									// B50 MAX (Max band step number of 50Hz)
	{0x3a0f, 0x40}, 				 									// WPT  (high threshold, settle band upper) > BPT
	{0x3a10, 0x70}, 				 									// BPT  (low  threshold, settle band lower) < WPT
	{0x3a1b, 0x10}, 				 									// WPT2 (high threshold, hold band upper)   >= WPT
	{0x3a1e, 0xb0}, 				 							 		// BPT2 (low  threshold, hold band lower)   <= BPT
	{0x3a11, 0xcf}, 				 									// HIGH VPT (fast AEC decrease trigger) > WPT2
	{0x3a1f, 0x9f},  			 							 			// LOW VPT (fast AEC increase trigger) < BPT2
	{0x4001, 0x02}, 				 							 		// BLC CTRL01
	{0x4004, 0x04}, 				 							 		// DEBUG MODE (BLACK LINE NUM)
	{0x4000, 0x01}, 				 							 		// BLC CTRL00
	{0x4002, 0x47}, 				 							 		// BLC CTRL02
	{0x4009, 0x40}, 													// Black Level Target
	{0x4050, 0x6e}, {0x4051, 0x8f}, 							 		// BLC DEBUG MODE 0x400A~4067
	{0x3800, 0x00}, {0x3801, 0x02}, 									// TIMING_X_ADDR_START  0
	{0x3802, 0x00}, {0x3803, 0x01}, 									// TIMING_Y_ADDR_START  0
	{0x3804, 0x0a}, {0x3805, 0x33}, 									// TIMING_X_ADDR_END  	2611
	{0x3806, 0x07}, {0x3807, 0xa3}, 									// TIMING_Y_ADDR_END  	1955
	{0x3808, 0x0a}, {0x3809, 0x20}, 									// TIMING_X_OUTPUT_SIZE - 2592
	{0x380a, 0x07}, {0x380b, 0x98}, 									// TIMING_Y_OUTPUT_SIZE - 1944
	{0x380c, 0x0a}, {0x380d, 0xce}, 									/* HTS = 2766 (0x0ACE) */
	{0x380e, 0x08}, {0x380f, 0x3c}, 									/* VTS = 2108 (0x083C) */
	{0x3814, 0x11}, {0x3815, 0x11}, 									// TIMING_X/Y_INC
	{0x4800, 0x04}, /* Gated Clock Mode */ 								// MIPI CTRL 00
	{0x4814, 0x20},														// MIPI CTRL 14
	{0x4815, 0x24},														// MIPI_DT_SPKT
	{0x4818, 0x0f},														// HS_ZERO_MIN (HIGH BYTE)
	{0x4819, 0x14},														// HS_ZERO_MIN (LOW BYTE)
	{0x482a, 0x24},														// UI_HS_ZERO_MIN
	{0x4837, 0x1e},														// PCLK_PERIOD
	{0x3503, 0x03}, /* Lock Gain, Exposure*/
	{0x3500, 0x00}, {0x3501, 0xff}, {0x3502, 0xff}, 					// FIXED AE (AEC)
	{0x350a, 0x00}, {0x350b, 0xff}, 									// FIXED GAIN (AGC)
	{0x3000, 0x00}, {0x3001, 0x00}, {0x3002, 0x00},						// SC_CMMN_PAD_OEN 0/1/2
	{0x0100, 0x01},
};

extern struct rts_isp_sensor_info *i2c_info = NULL;

static int ov5647_get_info(uint32_t isp_id, struct rts_isp_sensor_info *info)
{
	int i;
	struct rts_isp_snr_pwr *up = &info->power_up;
	struct rts_isp_snr_pwr *down = &info->power_down;
	i2c_info = info;

	if (isp_id >= SUPPORTED_ISP_NUM || !info) {
		return -RTS_ISP_EINVAL;
	}


	info->modes.mode[0].hdr = LINEAR_MODE;//RTS_ISP_HDR_NONE;
	info->modes.mode[0].size.w = 2592;
	info->modes.mode[0].size.h = 1944;
	info->modes.mode[0].fps = g_ov5647_fps_info_asic[0].fps;
	info->modes.num = 1;

	info->i2c.i2c_id = 0x36;

	info->i2c.addr_len = 2;
	info->i2c.data_len = 1;

	g_status->hdr = LINEAR_MODE;
	info->cur_hdr_mode = g_status->hdr;

	i = 0;
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_LOW, 0);
	set_power_item(&up->items[i++], SNR_HCLK, CLK_24M, 10000);
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_HIGH, 10000);
	up->num = i;

	i = 0;
	set_power_item(&down->items[i++], SNR_RST_GPIO, GPIO_LOW, 0);
	set_power_item(&down->items[i++], SNR_PWDN_GPIO, GPIO_HIGH, 0);
	set_power_item(&down->items[i++], SNR_HCLK, 0, 5000);
	down->num = i;

	return RTS_ISP_OK;
}

static const struct fps_info *ov5647_get_fps_info(uint16_t fps)
{
	int i;
	for (i = 0; i < ARRAY_SIZE(g_ov5647_fps_info_asic); i++)
		if (fps == g_ov5647_fps_info_asic[i].fps) {
			break;
		}
	if (i == ARRAY_SIZE(g_ov5647_fps_info_asic)) {
		return NULL;
	}
	return &g_ov5647_fps_info_asic[i];

}

static int ov5647_get_init_info(uint32_t isp_id,
								const struct rts_isp_sensor_mode *mode,
								struct rts_isp_sensor_init_info *info)
{
	const struct fps_info *fps_info;
	struct ov5647_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !info) {
		return -RTS_ISP_EINVAL;
	}

	status = &g_status[isp_id];
	status->hdr = mode->hdr;

	fps_info = ov5647_get_fps_info(mode->fps);
	if (!fps_info) {
		return -RTS_ISP_EINVAL;
	}

	set_init_i2c_regs(info->sensor_regs[0], g_ov5647_i2c_init_regs_asic, 0);

	info->interface.interface = SNR_INTERFACE_MIPI;
	info->interface.mipi.lanes = MIPI_LANE0 | MIPI_LANE1;
	info->interface.mipi.hs_term = 0x7;
	info->interface.type = RAW_SENSOR;
	info->interface.bit_depth = SNR_10BIT;
	info->mipi_behavor = NONE_HDR;
	info->size.w = 2611;
	info->size.h = 1955;
	info->start.x = 0;
	info->start.y = 0;
	info->hts = fps_info->hts;
	info->pclk = fps_info->clk;
	info->min_vts = status->min_vts = 2108;
	info->max_vts = info->min_vts * 15;

	status->exp_step = 1e6 * info->hts / info->pclk; /* us */
	return RTS_ISP_OK;
}
static int ov5647_start(uint32_t isp_id)
{
	struct ov5647_status *status;
	if (isp_id >= SUPPORTED_ISP_NUM) {
		return -RTS_ISP_EINVAL;
	}
	status = &g_status[isp_id];
	status->last_exposure = 0;
	return RTS_ISP_OK;
}

static int ov5647_get_exposure_range(uint32_t isp_id, uint32_t vts,
									 float ratio[RTS_ISP_HDR_CHAN_MAX - 1],
									 float min_exposure[RTS_ISP_HDR_CHAN_MAX],
									 float max_exposure[RTS_ISP_HDR_CHAN_MAX])
{
	struct ov5647_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM) {
		return -RTS_ISP_EINVAL;
	}

	status = &g_status[isp_id];
	min_exposure[0] = status->exp_step;
	max_exposure[0] = (vts - 0) * status->exp_step;
	//printf("vts:%d  exp_step:%f.\r\n", vts, status->exp_step);

	return RTS_ISP_OK;
}

static uint16_t get_sensor_gain_reg(float fAGain, struct ov5647_status *status)
{
	int i;
	uint16_t gain = fAGain * 16;
	if (gain >= 0xf8) {
		gain = 0xf8;
	}

	status->num = gain;
	return  gain;
}

static float get_sensor_real_gain(uint16_t wAGain)
{
	return wAGain / 16.0f;
}

uint16_t clip_d_word(uint16_t current, uint16_t minimum, uint16_t maximum)
{
	if (current > maximum) {
		return maximum;
	}
	if (current < minimum) {
		return minimum;
	}
	return current;
}
static int ov5647_get_tuned_again(uint32_t isp_id,
								  float again[RTS_ISP_HDR_CHAN_MAX])
{
	int gain_reg;
	struct ov5647_status *status;
	if (isp_id >= SUPPORTED_ISP_NUM || !again) {
		return -RTS_ISP_EINVAL;
	}
	status = &g_status[isp_id];
	gain_reg = get_sensor_gain_reg(again[0], status);
	again[0] = get_sensor_real_gain(gain_reg);
	return RTS_ISP_OK;
}
static int ov5647_get_tuned_dgain(uint32_t isp_id,
								  float dgain[RTS_ISP_HDR_CHAN_MAX])
{
	if (isp_id >= SUPPORTED_ISP_NUM || !dgain) {
		return -RTS_ISP_EINVAL;
	}
	dgain[0] = 1.0f;
	return RTS_ISP_OK;
}

static int ov5647_get_exposure_gain_info(uint32_t isp_id,
		const struct rts_isp_sensor_exp_gain *exp_gain,
		struct rts_isp_sync_regs *regs)
{
	int i;
	uint32_t vts;
	struct ov5647_status *status;
	struct rts_isp_sync_reg *reg;
	uint32_t exposure_reg;

	if (isp_id >= SUPPORTED_ISP_NUM || !exp_gain || !regs) {
		return -RTS_ISP_EINVAL;
	}

	status = &g_status[isp_id];
	vts = exp_gain->vts;
	reg = regs->reg;

	i = 0;
	if (abs(status->last_exposure - exp_gain->exposure[0]) > 0.001f) {
		exposure_reg = exp_gain->exposure[0] / status->exp_step * 16.0f + 0.5f; /* 1/16-line units */
		set_sync_i2c(&reg[i++], 0x3500, ((exposure_reg >> 12) & 0x0f));
		set_sync_i2c(&reg[i++], 0x3501, ((exposure_reg >> 4) & 0xff) * 2);
		set_sync_i2c(&reg[i++], 0x3502, exposure_reg & 0xff);
		status->last_exposure = exp_gain->exposure[0];
	}
	set_sync_i2c(&reg[i++], 0x350A, status->num >> 8);
	set_sync_i2c(&reg[i++], 0x350B, status->num  & 0xff);
	set_sync_i2c(&reg[i++], 0x380E, vts >> 8);
	set_sync_i2c(&reg[i++], 0x380F, vts & 0xff);

	regs->num = i;
	return RTS_ISP_OK;
}

static int ov5647_set_mirror_flip(uint32_t isp_id,
								  struct rts_isp_sensor_mirror_flip *mf_info)
{
	int i;
	uint16_t bySnrImgDir;
	struct rts_isp_sync_reg *reg;

	bySnrImgDir = mf_info->mirror_en != 0;
	bySnrImgDir = (mf_info->flip_en != 0) << 1 | bySnrImgDir;
	mf_info->delay_frames = 1;

	i = 0;
	reg = mf_info->regs.reg;

	switch (bySnrImgDir) { //
	case 0: //normal
	default:
		set_sync_i2c(&reg[i++], 0x3820, 0x00);
		set_sync_i2c(&reg[i++], 0x3821, 0x06);
		break;
	case 1: 	// Mirror
		set_sync_i2c(&reg[i++], 0x3820, 0x00);
		set_sync_i2c(&reg[i++], 0x3821, 0x00);
		break;
	case 2: 		// VFlip
		set_sync_i2c(&reg[i++], 0x3820, 0x02);
		set_sync_i2c(&reg[i++], 0x3821, 0x00);
		break;
	case 3: 	// Rotate
		set_sync_i2c(&reg[i++], 0x3820, 0x02);
		set_sync_i2c(&reg[i++], 0x3821, 0x01);
		break;
	}
	mf_info->regs.num = i;

	return RTS_ISP_OK;
}

static int ov5647_check(uint32_t isp_id)
{
	int ret;
	int id;
	struct rts_isp_i2c_reg reg;

	rts_isp_sensor_access_prepare();

	reg.addr = 0x300a;
	ret = rts_isp_read_sensor_reg(isp_id, &reg);
	if (ret) {
		rts_isp_sensor_access_unprepare();
		return ret;
	}
	id = reg.data << 8;

	reg.addr = 0x300b;
	ret = rts_isp_read_sensor_reg(isp_id, &reg);

	rts_isp_sensor_access_unprepare();

	if (ret) {
		return ret;
	}
	id |= reg.data;

	if (id == 0x5647) {
		return RTS_ISP_OK;
	} else {
		return -RTS_ISP_EINVAL;
	}
}

static const struct rts_isp_sensor_ops ov5647_ops = {
	.ops_version = SENSOR_OPS_VERSION,
	.name = "ov5647",
	.get_info = ov5647_get_info,
	.get_init_info = ov5647_get_init_info,
	.start = ov5647_start,
	.get_exposure_range = ov5647_get_exposure_range,
	.get_tuned_again = ov5647_get_tuned_again,
	.get_tuned_dgain = ov5647_get_tuned_dgain,
	.get_exposure_gain_info = ov5647_get_exposure_gain_info,
	.set_mirror_flip = ov5647_set_mirror_flip,
	.check = ov5647_check,
};


const struct rts_isp_sensor_ops *rts_isp_get_sensor_ops(void)
{
	return &ov5647_ops;
}