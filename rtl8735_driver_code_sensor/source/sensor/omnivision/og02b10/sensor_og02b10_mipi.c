/*
 * Realtek Semiconductor Corp.
 * Copyright (C) 2023 Mike Wong <mike.wong@realtek.com>
 */

#include <stdio.h>
#include <platform_conf.h>
#include <math.h>
#include <isp_reg_lib.h>
#include <sensor_entry.h>
#include "rts_isp_sensor_lib.h"

//#if _OG02B10_SENSOR_

// #define DEBUG
#ifdef DEBUG
#define debug(fmt, ...) printf(fmt, ##__VA_ARGS__)
#else
#define debug(fmt, ...)
#endif

#define ARRAY_SIZE(array) (sizeof(array) / sizeof(array[0]))
#define abs(x) ((x) >= 0 ? (x) : -(x))

#define SUPPORTED_ISP_NUM 1
#define RTS_ISP_HDR_CHAN_MAX 2
#define ORIENTATION 0												/* Default sensor mirror and flip mode => 0:default, 1:rotate180 */
/* @ANALOG_GAIN: spec §3.3 → 0x3508 Bit[4:0] coarse real gain + 0x3509 Bit[7:4] fine real gain,
 * 1x => 0x3508=0x01 / 0x3509=0x00. Case A: raw = gain x 16 (4 fractional bits). */
#define ANALOG_GAIN_UNIT 16						/* 1x → 0x3508=0x01, 0x3509=0x00 */
#define ANALOG_GAIN_MAX_RATIO (float) 16f				/* min(sensor max 31.9375x, 16x ISP cap) */
#define ANALOG_GAIN_MAX 0x100						/* 16x x 16 = min(sensor max, 16x ISP cap) */

struct fps_info {
	float fps;
	uint32_t hts;
	uint32_t vts;
	uint32_t clk;
};

struct og02b10_status {
	enum rts_isp_sensor_hdr_mode hdr;
	float exp_step;
	float last_exposure[2];		/* exposure cache: [0]=long channel, [1]=short channel */
	uint16_t last_vts;
	uint16_t min_vts;
	//struct rts_isp_i2c_reg regs1[3];
};

static struct og02b10_status g_status[SUPPORTED_ISP_NUM] = {[0].hdr = LINEAR_MODE};

/* Linear frame rate table*/
static const struct fps_info g_og02b10_fps_info[] = {
/*   FPS    HTS     VTS   PCLK    */
	{90.0, (936*2), 936, 157697280},
};

static struct rts_isp_i2c_reg g_og02b10_i2c_init_regs[] = {
	/* ---------Linear-------- */
	/* 1280x720 90fps MCLK24MHz MIPI800000000Mbps PCK158MHz 2Lane 10bit */
	{0x0103, 0x01},
	{0x0100, 0x00},
	{0x0106, 0x00},
	{0x010C, 0x02},
	{0x010B, 0x01},
	{0x0300, 0x01},
	{0x0302, 0x32},
	{0x0303, 0x00},
	{0x0304, 0x03},
	{0x0305, 0x02},
	{0x0306, 0x01},
	{0x030D, 0x5A},
	{0x030E, 0x04},
	{0x3001, 0x02},
	{0x3004, 0x00},
	{0x3005, 0x00},
	{0x3006, 0x0A},
	{0x3011, 0x0D},
	{0x3014, 0x04},
	{0x301C, 0xF0},
	{0x3020, 0x20},
	{0x302C, 0x00},
	{0x302D, 0x00},
	{0x302E, 0x00},
	{0x302F, 0x03},
	{0x3030, 0x10},
	{0x303F, 0x03},
	{0x3103, 0x00},
	{0x3106, 0x08},
	{0x31FF, 0x01},
	{0x3206, 0xC0},
	{0x3501, 0x03},
	{0x3502, 0x9C},
	{0x3506, 0x00},
	{0x3507, 0x00},
	{0x3620, 0x67},
	{0x3633, 0x78},
	{0x3662, 0x65},
	{0x3664, 0xB0},
	{0x3666, 0x70},
	{0x3670, 0x68},
	{0x3674, 0x10},
	{0x3675, 0x00},
	{0x367E, 0x90},
	{0x3680, 0x84},
	{0x3683, 0x96},
	{0x36A2, 0x04},
	{0x36A3, 0x80},
	{0x36B0, 0x00},
	{0x3700, 0x35},
	{0x3704, 0x39},
	{0x370A, 0x50},
	{0x3712, 0x00},
	{0x3713, 0x02},
	{0x3778, 0x00},
	{0x379B, 0x01},
	{0x379C, 0x10},
	{0x3800, 0x00},
	{0x3801, 0xA0},
	{0x3802, 0x01},
	{0x3803, 0x22},
	{0x3804, 0x05},
	{0x3805, 0xAF},
	{0x3806, 0x04},
	{0x3807, 0x01},
	{0x3808, 0x05},
	{0x3809, 0x00},
	{0x380A, 0x02},
	{0x380B, 0xD0},
	{0x380C, 0x03},
	{0x380D, 0xA8},
	{0x380E, 0x03},
	{0x380F, 0xA8},
	{0x3810, 0x00},
	{0x3811, 0x08},
	{0x3812, 0x00},
	{0x3813, 0x09},
	{0x3814, 0x11},
	{0x3815, 0x11},
	{0x3816, 0x00},
	{0x3817, 0x01},
	{0x3818, 0x00},
	{0x3819, 0x05},
	{0x3820, 0x00},
	{0x3821, 0x00},
	{0x382B, 0x32},
	{0x382C, 0x0A},
	{0x382D, 0xF8},
	{0x3881, 0x44},
	{0x3882, 0x02},
	{0x3883, 0x8C},
	{0x3885, 0x07},
	{0x389D, 0x03},
	{0x38A6, 0x00},
	{0x38A7, 0x01},
	{0x38B3, 0x07},
	{0x38B1, 0x03},
	{0x38E5, 0x02},
	{0x38E7, 0x00},
	{0x38E8, 0x00},
	{0x3910, 0xFF},
	{0x3911, 0xFF},
	{0x3912, 0x08},
	{0x3913, 0x00},
	{0x3914, 0x00},
	{0x3915, 0x00},
	{0x391C, 0x00},
	{0x3920, 0xFF},
	{0x3921, 0x80},
	{0x3922, 0x00},
	{0x3923, 0x00},
	{0x3924, 0x05},
	{0x3925, 0x00},
	{0x3926, 0x00},
	{0x3927, 0x00},
	{0x3928, 0x1A},
	{0x392D, 0x03},
	{0x392E, 0xA8},
	{0x392F, 0x08},
	{0x4001, 0x00},
	{0x4003, 0x40},
	{0x4008, 0x04},
	{0x4009, 0x1B},
	{0x400C, 0x04},
	{0x400D, 0x1B},
	{0x4010, 0xF4},
	{0x4011, 0x00},
	{0x4016, 0x00},
	{0x4017, 0x04},
	{0x4042, 0x11},
	{0x4043, 0x70},
	{0x4045, 0x00},
	{0x4409, 0x1F},
	{0x440E, 0xFF},
	{0x4509, 0x00},
	{0x450B, 0x00},
	{0x4600, 0x00},
	{0x4601, 0x50},
	{0x4708, 0x09},
	{0x470C, 0x81},
	{0x4710, 0x06},
	{0x4711, 0x00},
	{0x4800, 0x00},
	{0x481F, 0x30},
	{0x4837, 0x14},
	{0x4F00, 0x00},
	{0x4F07, 0x00},
	{0x4F08, 0x03},
	{0x4F09, 0x08},
	{0x4F0C, 0x03},
	{0x4F0D, 0x70},
	{0x4F10, 0x00},
	{0x4F11, 0x00},
	{0x4F12, 0x07},
	{0x4F13, 0xE2},
	{0x5000, 0x1F},
	{0x5001, 0x20},
	{0x5026, 0x00},
	{0x5B00, 0x03},
	{0x5C00, 0x00},
	{0x5C01, 0x2C},
	{0x5C02, 0x00},
	{0x5C03, 0x7F},
	{0x5E00, 0x00},
	{0x5E01, 0x41},
	{0x3501, 0x03},
	{0x3502, 0x9C},
	{0x0100, 0x01}
};
/* @ANALOG_GAIN_TABLE: spec →gain coefficients, mapping formula */

static int og02b10_get_info(uint32_t isp_id, struct rts_isp_sensor_info *info)
{
	int i;
	struct rts_isp_snr_pwr *up = &info->power_up;
	struct rts_isp_snr_pwr *down = &info->power_down;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	i = 0;
	info->modes.mode[i].hdr = LINEAR_MODE;
	info->modes.mode[i].size.w = 1280;
	info->modes.mode[i].size.h = 720;
	info->modes.mode[i].fps = g_og02b10_fps_info[0].fps;
	i++;
	info->modes.mode[i].hdr = HDR_MODE;
	info->modes.mode[i].size.w = 1280;
	info->modes.mode[i].size.h = 720;
	info->modes.mode[i].fps = g_og02b10_fps_info[0].fps;
	i++;
	info->modes.num = i;

	info->i2c.i2c_id = 0x60;
	info->i2c.addr_len = 2;
	info->i2c.data_len = 1;

	info->cur_hdr_mode = g_status->hdr;

	i = 0;
	set_power_item(&up->items[i++], SNR_HCLK, CLK_24M, 0);
	
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_LOW, 0);
	set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 0);
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_HIGH, 5000);
	set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_HIGH, 5000);
	up->num = i;

	i = 0;
	set_power_item(&down->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 0);
	set_power_item(&down->items[i++], SNR_HCLK, CLK_NONE, 0);
	down->num = i;

	return RTS_ISP_OK;
}

static const struct fps_info *og02b10_get_fps_info(uint16_t fps,
				const struct rts_isp_sensor_mode *mode)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(g_og02b10_fps_info); i++)
		if (fps == g_og02b10_fps_info[i].fps)
			break;
	if (i == ARRAY_SIZE(g_og02b10_fps_info))
		return NULL;
	return &g_og02b10_fps_info[i];

}

static int og02b10_get_init_info(uint32_t isp_id,
				const struct rts_isp_sensor_mode *mode,
				   struct rts_isp_sensor_init_info *info)
{
	const struct fps_info *fps_info;
	struct og02b10_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	status->hdr = mode->hdr;

	fps_info = og02b10_get_fps_info(mode->fps, mode);

	if (!fps_info)
		return -RTS_ISP_EINVAL;

	set_init_i2c_regs(info->sensor_regs[0],
			g_og02b10_i2c_init_regs, 0);
	info->interface.interface = SNR_INTERFACE_MIPI;
	info->interface.mipi.lanes = MIPI_LANE0 | MIPI_LANE1;
	info->interface.mipi.hs_term = 0x5;
	info->interface.type = RAW_SENSOR;
	info->interface.bit_depth = SNR_10BIT;
	info->mipi_behavor = NONE_HDR;

	info->size.w = 1280;
	info->size.h = 720;
	info->start.x = 0;
	info->start.y = 0;
	info->hts = fps_info->hts;
	info->min_vts = fps_info->vts;
	status->min_vts = info->min_vts;
	info->pclk = fps_info->clk;
	info->max_vts = 65535 - info->min_vts;

	status->exp_step = 1e6 * info->hts / info->pclk; /* us */
	info->exposure_step = status->exp_step;

	return RTS_ISP_OK;
}

static int og02b10_start(uint32_t isp_id)
{
	struct og02b10_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	status->last_exposure[0] = 0;
	status->last_exposure[1] = 0;

	return RTS_ISP_OK;
}

uint32_t clip_d_word(uint16_t current, uint32_t minimum, uint32_t maximum)
{
	if (current > maximum)
		return maximum;
	if (current < minimum)
		return minimum;
	return current;
}

static int og02b10_get_exposure_range(uint32_t isp_id, uint32_t vts,
					 float ratio[RTS_ISP_HDR_CHAN_MAX - 1],
					 float min_exposure[RTS_ISP_HDR_CHAN_MAX],
					 float max_exposure[RTS_ISP_HDR_CHAN_MAX])
{
	struct og02b10_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	min_exposure[0] = 1 * status->exp_step;
	max_exposure[0] = (vts - 12) * status->exp_step;

	return RTS_ISP_OK;
}

static uint16_t get_sensor_gain_reg(float fgain)
{
	/* Case A: raw = fgain x ANALOG_GAIN_UNIT (16); round to nearest so the
	 * reg -> real gain round-trip stays within +/-0.5 LSB. */
	uint16_t reg_value = (uint16_t)(fgain * ANALOG_GAIN_UNIT + 0.5f);

	reg_value = (uint16_t)clip_d_word(reg_value, ANALOG_GAIN_UNIT, ANALOG_GAIN_MAX);

	return reg_value;
}

static uint16_t get_sensor_dgain_reg(float fgain)
{
	uint16_t reg_value = 0;

	reg_value = (uint16_t)(fgain * 1024.0);
	reg_value = clip_d_word(reg_value, 1024, 1024 * 4);

	return reg_value;
}

static float get_sensor_real_gain(uint16_t reg_value)
{
	/* Case A: reg → fgain = reg / ANALOG_GAIN_UNIT (16) */
	return ((float)reg_value / (float)ANALOG_GAIN_UNIT);
}

static float get_sensor_real_dgain(uint16_t reg_value)
{

	return (float)reg_value / 1024;

}

static int og02b10_get_tuned_again(uint32_t isp_id,
				  float again[RTS_ISP_HDR_CHAN_MAX])
{
	int gain_reg;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	gain_reg = get_sensor_gain_reg(again[0]);
	again[0] = get_sensor_real_gain(gain_reg);

	return RTS_ISP_OK;
}

static int og02b10_get_tuned_dgain(uint32_t isp_id,
				  float dgain[RTS_ISP_HDR_CHAN_MAX])
{
	if (isp_id >= SUPPORTED_ISP_NUM || !dgain)
		return -RTS_ISP_EINVAL;

	dgain[0] = 1.0f;

	return RTS_ISP_OK;
}

static int og02b10_get_exposure_gain_info(uint32_t isp_id,
			const struct rts_isp_sensor_exp_gain *exp_gain,
			struct rts_isp_sync_regs *regs)
{
	int i;
	uint16_t frame_length;
	uint16_t exposure;
	uint16_t Again_reg;
	uint16_t vblank_val;
	uint16_t reg_step  = 1;
	uint16_t line_step = 1;
	struct og02b10_status *status;
	struct rts_isp_sync_reg *reg;

	if (isp_id >= SUPPORTED_ISP_NUM || !exp_gain || !regs)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	frame_length = exp_gain->vts;
	exposure = (uint16_t)(exp_gain->exposure[0] / status->exp_step + 0.5f);
	exposure = (uint16_t)clip_d_word(exposure, 1, frame_length - 12);
	exposure = (exposure / line_step) * line_step;
	exposure /= reg_step;

	Again_reg = get_sensor_gain_reg(exp_gain->analog_gain[0] *
				       exp_gain->digital_gain[0]);

	reg = regs->reg;
	i = 0;
	vblank_val = frame_length - 0;
	/* set vts */
	if (abs(status->last_vts - frame_length) > 0.001f) {
		/* vbl_regs_lin_start */
		set_sync_i2c(&reg[i++], 0x380E, (vblank_val >> 8) & 0xff);
		set_sync_i2c(&reg[i++], 0x380F, vblank_val & 0xff);
		/* vbl_regs_lin_end */
		status->last_vts = frame_length;
	}

	/* set exposure */
	if (abs(status->last_exposure[0] - exp_gain->exposure[0]) > 0.001f) {
		/* exp_regs_lin_start */
		set_sync_i2c(&reg[i++], 0x3501, (exposure >> 8) & 0xff);
		set_sync_i2c(&reg[i++], 0x3502, exposure & 0xff);
		/* exp_regs_lin_end */
		status->last_exposure[0] = exp_gain->exposure[0];
	}


	/* gain_regs_lin_start */
	set_sync_i2c(&reg[i++], 0x3508, (Again_reg >> 4) & 0x1f);
	set_sync_i2c(&reg[i++], 0x3509, (Again_reg << 4) & 0xf0);
	/* gain_regs_lin_end */

	if (Again_reg>128) // gain > 8x , GS one pulse
		set_sync_i2c(&reg[i++], 0x38b1, 0x00);
	else
		set_sync_i2c(&reg[i++], 0x38b1, 0x02);

	regs->num = i;

	return RTS_ISP_OK;
}

static int og02b10_set_mirror_flip(uint32_t isp_id,
								  struct rts_isp_sensor_mirror_flip *mf_info)
{
	int i;
	uint16_t bySnrImgDir;
	struct rts_isp_sync_reg *reg;

	if (isp_id >= SUPPORTED_ISP_NUM || !mf_info)
		return -RTS_ISP_EINVAL;

	bySnrImgDir = mf_info->mirror_en != 0;
	bySnrImgDir = (mf_info->flip_en != 0) << 1 | bySnrImgDir;
	mf_info->delay_frames = 1;

	i = 0;
	reg = mf_info->regs.reg;

	switch(bySnrImgDir)//
	{
		case 0: // Normal
		default:
			set_sync_i2c(&reg[i++], 0x3820, 0x00);
			set_sync_i2c(&reg[i++], 0x3821, 0x00);
			set_sync_i2c(&reg[i++], 0x3811, 0x08);
			set_sync_i2c(&reg[i++], 0x3813, 0x09);
		break;
		case 1: // Mirror
			set_sync_i2c(&reg[i++], 0x3820, 0x00);
			set_sync_i2c(&reg[i++], 0x3821, 0x04);
			set_sync_i2c(&reg[i++], 0x3811, 0x09);
			set_sync_i2c(&reg[i++], 0x3813, 0x09);
			
		break;
		case 2: // Vflip
			set_sync_i2c(&reg[i++], 0x3820, 0x44);
			set_sync_i2c(&reg[i++], 0x3821, 0x00);
			set_sync_i2c(&reg[i++], 0x3811, 0x08);
			set_sync_i2c(&reg[i++], 0x3813, 0x08);
		break;
		case 3: // Rotate
			set_sync_i2c(&reg[i++], 0x3820, 0x44);
			set_sync_i2c(&reg[i++], 0x3821, 0x04);
			set_sync_i2c(&reg[i++], 0x3811, 0x09);
			set_sync_i2c(&reg[i++], 0x3813, 0x08);
		break;
	}

	mf_info->regs.num = i;
	return RTS_ISP_OK;
}

static int og02b10_check(uint32_t isp_id)
{
	return RTS_ISP_OK;
	int ret;
	uint32_t id = 0;
	struct rts_isp_i2c_reg reg;

	rts_isp_sensor_access_prepare();

	/* Chip ID byte 0 */
	reg.addr = 0x0100;
	ret = rts_isp_read_sensor_reg(isp_id, &reg);
	if (ret) {
		rts_isp_sensor_access_unprepare();
		return ret;
	}
	id |= ((uint32_t)((reg.data & 0x01)));

	rts_isp_sensor_access_unprepare();

	if (id == 0x01)
		return RTS_ISP_OK;
	else
		return -RTS_ISP_EINVAL;
}

static const struct rts_isp_sensor_ops og02b10_ops = {
	.ops_version = SENSOR_OPS_VERSION,
	.name = "og02b10",
	.get_info = og02b10_get_info,
	.get_init_info = og02b10_get_init_info,
	.start = og02b10_start,
	.get_exposure_range = og02b10_get_exposure_range,
	.get_tuned_again = og02b10_get_tuned_again,
	.get_tuned_dgain = og02b10_get_tuned_dgain,
	.get_exposure_gain_info = og02b10_get_exposure_gain_info,
	.set_mirror_flip = og02b10_set_mirror_flip,
	.check = og02b10_check,
};

const struct rts_isp_sensor_ops *rts_isp_get_sensor_ops(void)
{
	return &og02b10_ops;
}

//#endif