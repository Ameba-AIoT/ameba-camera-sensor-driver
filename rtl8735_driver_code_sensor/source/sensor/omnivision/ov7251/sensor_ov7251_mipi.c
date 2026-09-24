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

#define ORIENTATION 		0	//0=default, 1=rotate180
#define SENSOR_ID_SELECTION	0	/* 0 = 0xC0, 1 = 0xE0*/

struct fps_info {
	float fps;
	uint32_t hts;
	uint32_t clk;
};

struct ov7251_status {
	enum rts_isp_sensor_hdr_mode hdr;
	int min_vts;
	float exp_step;
	float last_exposure;
	int num;
	struct rts_isp_i2c_reg regs1[3];
};

struct ov7251_gain_config {
	uint8_t regValue;
	uint16_t gainValue;
};

static struct ov7251_status g_status[SUPPORTED_ISP_NUM] = {[0].hdr = LINEAR_MODE};

static const struct fps_info g_ov7251_fps_info_asic[] = {
	{30.0f, 1856, 48000000},
};

static struct rts_isp_i2c_reg g_ov7251_i2c_init_regs_asic[] = {	
	{ 0x0103, 0x01 }, 														// RESET
	{ 0x0100, 0x00 },														// Standby Mode
	{ 0x3005, 0x00 },														// STROBE IO CTRL
	{ 0x3012, 0xc0 },{ 0x3013, 0xd2 },										// SC_MIPI_PHY
	{ 0x3014, 0x04 },														// SC_MIPI_SC_CTRL0
	{ 0x3016, 0x10 },{ 0x3017, 0x00 },{ 0x3018, 0x00 },{ 0x301a, 0x00 },	// SC_CLKRST 0/1/2/4
	{ 0x301b, 0x00 },{ 0x301c, 0x00 },										// SC_CLKRST 5/6
	{ 0x3023, 0x05 },														// SC_LOW_PWR_CTRL
	{ 0x3037, 0xf0 },														// SC_R37
	{ 0x3098, 0x04 },														// PLL2_PreDiv --> 12 MHz
	{ 0x3099, 0x28 },														// PLL2_MULT --> 480 MHz
	{ 0x309a, 0x05 },														// PLL2_Sys_Div --> 48 MHz  *
	{ 0x309b, 0x04 },														// PLL2_ADC_Div --> 240 MHz *
	// { 0x309d, 0x00 },														// PLL2_Divider --> 480 MHz
	{ 0x30b0, 0x0a },														// PLL1_PixDiv --> 60 MHz *
	{ 0x30b1, 0x01 },														// PLL1_Divider --> 600 MHz
	{ 0x30b3, 0x64 },														// PLL1_MULT --> 1200 MHz
	{ 0x30b4, 0x03 },														// PLL1_PreDiv --> 600 MHz
	{ 0x30b5, 0x05 },														// PLL1_mipi_divider --> 600 MHz *
	{ 0x3106, 0xda },														// SB_SRB_CTRL
	{ 0x3500, 0x00 },{ 0x3501, 0x00 },{ 0x3502, 0x20 },						// AEC EXPO
	{ 0x3503, 0x00 },														// GAIN/EXP MANUAL CTRL
	{ 0x3509, 0x10 },														// AEC_GAIN_CONVERT
	{ 0x350b, 0x10 },														// AEC_AGC_ADJ
	{ 0x3636, 0x00 },														// ANA_CTRL_36
	{ 0x3662, 0x01 },														// ANA_CORE_2
	{ 0x3666, 0x0a },														// ANA_CORE_6
	{ 0x37a8, 0x01 },{ 0x37a9, 0xc0 },										// FIFO_CTRL0_H/L
	{ 0x3800, 0x00 },{ 0x3801, 0x04 },										// TIMING_X_ADDR_START = 4
	{ 0x3802, 0x00 },{ 0x3803, 0x04 },										// TIMING_Y_ADDR_START = 4
	{ 0x3804, 0x02 },{ 0x3805, 0x8b },										// TIMING_X_ADDR_END = 651
	{ 0x3806, 0x01 },{ 0x3807, 0xeb },										// TIMING_Y_ADDR_END = 491
	{ 0x3808, 0x02 },{ 0x3809, 0x80 },										// TIMING_X_OUTPUT_SIZE = 640
	{ 0x380a, 0x01 },{ 0x380b, 0xe0 },										// TIMING_Y_OUTPUT_SIZE = 480
	{ 0x380c, 0x07 },{ 0x380d, 0x40 },										// HTS = 1856 
	{ 0x380e, 0x06 },{ 0x380f, 0xbc },										// VTS = 862
	{ 0x3810, 0x00 },{ 0x3811, 0x04 },										// TIMING_ISP_X_WIN = 4
	{ 0x3812, 0x00 },{ 0x3813, 0x05 },										// TIMING_ISP_Y_WIN = 5
	{ 0x3814, 0x11 },														// TIMING_X_INC
	{ 0x3815, 0x11 },														// TIMING_Y_INC
	{ 0x3820, 0x40 },{ 0x3821, 0x00 },										// TIMING_FORMAT 1/2
	{ 0x382f, 0x0e },														// TIMING_REG2F
	{ 0x3832, 0x00 },{ 0x3833, 0x05 },{ 0x3834, 0x00 },{ 0x3835, 0x0c },	// TIMING_REG 32/33/34/35
	{ 0x3837, 0x00 },														// DIGITAL_BINNING_CTRL
	{ 0x3b80, 0x00 },{ 0x3b81, 0xa5 },{ 0x3b82, 0x10 },{ 0x3b83, 0x00 },	// LED_PWM_REG 00/01/02/03
	{ 0x3b84, 0x08 },{ 0x3b85, 0x00 },{ 0x3b86, 0x01 },{ 0x3b87, 0x00 },	// LED_PWM_REG 04/05/06/07
	{ 0x3b88, 0x00 },{ 0x3b89, 0x00 },{ 0x3b8a, 0x00 },{ 0x3b8b, 0x05 },	// LED_PWM_REG 08/09/0a/0b
	{ 0x3b8c, 0x00 },{ 0x3b8d, 0x00 },{ 0x3b8e, 0x00 },{ 0x3b8f, 0x1a },	// LED_PWM_REG 0c/0d/0e/0f
	{ 0x3b94, 0x05 },{ 0x3b95, 0xf2 },{ 0x3b96, 0x40 },						// LED_PWM_REG 14/15/16
	{ 0x3c00, 0x89 },{ 0x3c01, 0x63 },{ 0x3c02, 0x01 },{ 0x3c03, 0x00 },	// LOWPWR 00/01/02/03
	{ 0x3c04, 0x00 },{ 0x3c05, 0x03 },{ 0x3c06, 0x00 },{ 0x3c07, 0x06 },	// LOWPWR 04/05/06/07
	{ 0x3c0c, 0x01 },{ 0x3c0d, 0xd0 },{ 0x3c0e, 0x02 },{ 0x3c0f, 0x0a },	// LOWPWR 0c/0d/0e/0f
	{ 0x4001, 0x42 },														// BLC_CTRL 01
	{ 0x4004, 0x04 },														// BLC_NUM
	{ 0x4005, 0x00 },														// BLC_MAN_CTRL
	{ 0x404e, 0x01 },														// BLC_AVG
	{ 0x4300, 0xff },{ 0x4301, 0x00 },										// DATA_MAX_H/L
	{ 0x4501, 0x48 },														// SC_REG1501
	{ 0x4600, 0x00 },{ 0x4601, 0x4e },										// READ_START_H/L
	{ 0x4801, 0x0f },{ 0x4806, 0x0f },										// MIPI_CTRL 01/06
	{ 0x4819, 0xaa },														// HS_ZERO_MIN LOW BYTE
	{ 0x4823, 0x3e },														// CLK_TRAIL_MIN LOW BYTE
	{ 0x4837, 0x19 },														// PCLK_PERIOD
	{ 0x4a0d, 0x00 },														// LVDS_R0D
	{ 0x5000, 0x85 },{ 0x5001, 0x80 },										// ISP_CTRL 00/01

	// Analog CTRL registers 0x3600 - 0x3635
	{ 0x3600, 0x1c },{ 0x3602, 0x62 },{ 0x3620, 0xb7 },{ 0x3622, 0x04 },
	{ 0x3626, 0x21 },{ 0x3627, 0x30 },{ 0x3630, 0x44 },{ 0x3631, 0x35 },
	{ 0x3634, 0x60 },
	// Analog CTRL registers 0x3663 - 0x3665
	{ 0x3663, 0x70 },{ 0x3664, 0xf0 },
	// Analog CTRL registers 0x3667 - 0x3684
	{ 0x3669, 0x1a },{ 0x366a, 0x00 },{ 0x366b, 0x50 },{ 0x3673, 0x01 },
	{ 0x3674, 0xef },{ 0x3675, 0x03 },
	// ???
	{ 0x3705, 0xc1 },{ 0x3709, 0x40 },{ 0x373c, 0x08 },{ 0x3742, 0x00 },
	{ 0x3757, 0xb3 },{ 0x3788, 0x00 },
	//LOW PWR CTRL REG 0x4a47, 0x4a49, 0x4a4b
	{ 0x4a47, 0x7f },{ 0x4a49, 0xf0 },{ 0x4a4b, 0x30 },

	{ 0x0100, 0x01 },														// Streaming
};

static int ov7251_get_info(uint32_t isp_id, struct rts_isp_sensor_info *info)
{
	int i;
	struct rts_isp_snr_pwr *up = &info->power_up;
	struct rts_isp_snr_pwr *down = &info->power_down;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	info->modes.mode[0].hdr = LINEAR_MODE;
	info->modes.mode[0].size.w = 640;
	info->modes.mode[0].size.h = 480;
	info->modes.mode[0].fps = g_ov7251_fps_info_asic[0].fps;
	info->modes.num = 1;
	
#if (SENSOR_ID_SELECTION == 0)
	info->i2c.i2c_id = 0x60;
#else
	info->i2c.i2c_id = 0x70;
#endif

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

static const struct fps_info *ov7251_get_fps_info(uint16_t fps)
{
	int i;
	for (i = 0; i < ARRAY_SIZE(g_ov7251_fps_info_asic); i++)
		if (fps == g_ov7251_fps_info_asic[i].fps)
			break;
	if (i == ARRAY_SIZE(g_ov7251_fps_info_asic))
		return NULL;
	return &g_ov7251_fps_info_asic[i];

}

static int ov7251_get_init_info(uint32_t isp_id,
				const struct rts_isp_sensor_mode *mode,
				struct rts_isp_sensor_init_info *info)
{
	const struct fps_info *fps_info;
	struct ov7251_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	status->hdr = mode->hdr;

	fps_info = ov7251_get_fps_info(mode->fps);
	if (!fps_info)
		return -RTS_ISP_EINVAL;
		
	set_init_i2c_regs(info->sensor_regs[0], g_ov7251_i2c_init_regs_asic, 3000);
	
	info->interface.interface = SNR_INTERFACE_MIPI;
	info->interface.mipi.lanes = MIPI_LANE0;
	info->interface.mipi.hs_term = 0x5;
	info->interface.type = RAW_SENSOR;
	info->interface.bit_depth = SNR_10BIT;
	info->mipi_behavor = NONE_HDR;
	info->size.w = 640;
	info->size.h = 480;
	info->start.x = 0;
	info->start.y = 0;
	info->hts = fps_info->hts;
	info->pclk = fps_info->clk;
	info->min_vts = status->min_vts = 862;
	info->max_vts = info->min_vts * 15;
	
	status->exp_step = 1e6 * info->hts / info->pclk; /* us */
	return RTS_ISP_OK;
}
static int ov7251_start(uint32_t isp_id)
{
	struct ov7251_status *status;
	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;
	status = &g_status[isp_id];
	status->last_exposure = 0;
	return RTS_ISP_OK;
}

static int ov7251_get_exposure_range(uint32_t isp_id, uint32_t vts,
					 float ratio[RTS_ISP_HDR_CHAN_MAX - 1],
					 float min_exposure[RTS_ISP_HDR_CHAN_MAX],
					 float max_exposure[RTS_ISP_HDR_CHAN_MAX])
{
	struct ov7251_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	if (status->hdr == LINEAR_MODE) {
		min_exposure[0] = 2.0f * status->exp_step;
  		max_exposure[0] = (vts - 4) * status->exp_step;
	}

	return RTS_ISP_OK;
}

static uint16_t get_sensor_gain_reg(float fAGain, struct ov7251_status *status)
{
	int i;
	uint16_t gain = fAGain * 16;
	if (gain < 0x10) 
    	gain = 0x10;
	if(gain >= 0xf8)
		gain = 0xf8;
		
	status->num = gain;
	return  gain;
}

static float get_sensor_real_gain(uint16_t wAGain)
{
	return wAGain / 16.0f;
}

uint16_t clip_d_word(uint16_t current, uint16_t minimum, uint16_t maximum)
{
	if (current > maximum)
		return maximum;
	if (current < minimum)
		return minimum;
	return current;
}
static int ov7251_get_tuned_again(uint32_t isp_id,
				  float again[RTS_ISP_HDR_CHAN_MAX])
{
	int gain_reg;
	struct ov7251_status *status;
	if (isp_id >= SUPPORTED_ISP_NUM || !again)
		return -RTS_ISP_EINVAL;
	status = &g_status[isp_id];
	gain_reg = get_sensor_gain_reg(again[0], status);
	again[0] = get_sensor_real_gain(gain_reg);
	return RTS_ISP_OK;
}
static int ov7251_get_tuned_dgain(uint32_t isp_id,
				  float dgain[RTS_ISP_HDR_CHAN_MAX])
{
	if (isp_id >= SUPPORTED_ISP_NUM || !dgain)
		return -RTS_ISP_EINVAL;
	dgain[0] = 1.0f;
	return RTS_ISP_OK;
}

static int ov7251_get_exposure_gain_info(uint32_t isp_id,
					 const struct rts_isp_sensor_exp_gain *exp_gain,
					 struct rts_isp_sync_regs *regs)
{
	int i;
	uint32_t vts;
	struct ov7251_status *status;
	struct rts_isp_sync_reg *reg;
	uint32_t exposure_rows;

	if (isp_id >= SUPPORTED_ISP_NUM || !exp_gain || !regs)
		return -RTS_ISP_EINVAL;
		
	status = &g_status[isp_id];
	vts = exp_gain->vts;
	reg = regs->reg;
	
	i = 0;
	uint32_t exposure_reg;

	exposure_reg = exp_gain->exposure[0] / status->exp_step * 16.0f + 0.5f; /* 1/16-line units */

	if (abs(status->last_exposure - exp_gain->exposure[0]) > 0.001f) {
		set_sync_i2c(&reg[i++], 0x3501, exposure_reg >> 8);
		set_sync_i2c(&reg[i++], 0x3502, exposure_reg & 0xff);
		status->last_exposure = exposure_reg * status->exp_step / 16.0f;   /* actual applied */
	}
	set_sync_i2c(&reg[i++], 0x350B, status->num);
	set_sync_i2c(&reg[i++], 0x380E, vts >> 8);
	set_sync_i2c(&reg[i++], 0x380F, vts & 0xff);

	regs->num = i;
	regs->num = i;
	return RTS_ISP_OK;
}

static int ov7251_set_mirror_flip(uint32_t isp_id,
								  struct rts_isp_sensor_mirror_flip *mf_info)
{
	return RTS_ISP_OK;
}

static int ov7251_check(uint32_t isp_id)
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

	if (ret)
		return ret;
	id |= reg.data;
		
	if (id == 0x7750)
		return RTS_ISP_OK;
	else
		return -RTS_ISP_EINVAL;
}

static const struct rts_isp_sensor_ops ov7251_ops = {
	.ops_version = SENSOR_OPS_VERSION,
	.name = "ov7251",
	.get_info = ov7251_get_info,
	.get_init_info = ov7251_get_init_info,
	.start = ov7251_start,
	.get_exposure_range = ov7251_get_exposure_range,
	.get_tuned_again = ov7251_get_tuned_again,
	.get_tuned_dgain = ov7251_get_tuned_dgain,
	.get_exposure_gain_info = ov7251_get_exposure_gain_info,
	.set_mirror_flip = ov7251_set_mirror_flip,
	.check = ov7251_check,
};


const struct rts_isp_sensor_ops *rts_isp_get_sensor_ops(void)
{
	return &ov7251_ops;
}