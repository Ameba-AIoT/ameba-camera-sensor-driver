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

struct gc02m1_status {
	enum rts_isp_sensor_hdr_mode hdr;
	int min_vts;
	float exp_step;
	float last_exposure;
	float last_gain;
	int num;
};

struct gc02m1_gain_config {
	uint8_t reg_02b4;
	uint8_t reg_02b3;
	uint8_t reg_02b8;
	uint8_t reg_02b9;
	uint8_t reg_0515;
	uint8_t reg_0519;
	uint8_t reg_02d9;
	uint16_t value;
};

static struct gc02m1_status g_status[SUPPORTED_ISP_NUM] = {[0].hdr = LINEAR_MODE};

static const struct fps_info g_gc02m1_fps_info[] = {
	{30, 2192, 84000000},
};

static struct rts_isp_i2c_reg g_gc02m1_i2c_init_regs[] = {
	//Initial Settings
	{0xfc, 0x01}, // PLL enable
	{0xf4, 0x41}, // Group hold [4]
	{0xf5, 0xe3}, // PLL LDO set
	{0xf6, 0x44}, 
	{0xf8, 0x38}, // PLL_Mode2
	{0xf9, 0x82}, // Analog PWD
	{0xfa, 0x00}, // I2C Device ID
	{0xfd, 0x80}, 
	{0xfc, 0x81}, // PLL Enable
	
	//Page 3 Register Settings
	{0xfe, 0x03}, // System Reset
	{0x01, 0x0b}, // DPHY_EN 
	{0xf7, 0x01}, 
	{0xfc, 0x80}, // PLL Enable
	{0xfc, 0x80}, // PLL Enable 
	{0xfc, 0x80}, // PLL Enable
	{0xfc, 0x8e}, // PLL Enable

	//Page 0 Register Settings
	{0xfe, 0x00}, // System Reset
	{0x87, 0x09}, 
	{0xee, 0x72}, 

	//Page 1 Register Settings
	{0xfe, 0x01}, // System Reset
	{0x8c, 0x90}, // Test image

	//Page 0 Register Settings
	{0xfe, 0x00}, // System Reset
	{0x90, 0x00}, 
	{0x03, 0x04},{0x04, 0x7d}, // Shutter Time = 1149 / 0x047d
	{0x41, 0x04},{0x42, 0xf4}, // VTS = 1268 / 0x04f4
	{0x05, 0x04},{0x06, 0x48}, // HTS = 1096*2 = 2192 / 0x0448
	{0x07, 0x00},{0x08, 0x18}, // VBLANK [13:0] = 24 / 0x0018
	{0x9d, 0x18}, // MIN_VB[5:0] = 24 / 0x18
	{0x0d, 0x04},{0x0e, 0xbc}, // WIN_HEIGHT [10:0] = 1212 / 0x04bc
	{0x17, 0x80}, // Flip/Mirror
	{0x19, 0x04}, 
	{0x24, 0x00}, 
	{0x56, 0x20}, 
	{0x5b, 0x00}, 
	{0x5e, 0x01}, 
	{0x21, 0x3c}, 
	{0x44, 0x20}, 
	{0xcc, 0x01}, 
	{0x1a, 0x04}, 
	{0x1f, 0x11}, 
	{0x27, 0x30}, 
	{0x2b, 0x00}, 
	{0x33, 0x00}, 
	{0x53, 0x90}, 
	{0xe6, 0x50}, 
	{0x39, 0x07}, 
	{0x43, 0x04}, 
	{0x46, 0x4a}, 
	{0x7c, 0xa0}, 
	{0xd0, 0xbe}, 
	{0xd1, 0x60}, 
	{0xd2, 0x40}, 
	{0xd3, 0xf3}, 
	{0xde, 0x1d}, 
	{0xcd, 0x05}, 
	{0xce, 0x6f}, 
	{0xfc, 0x88}, // PLL Enable

	//Page 0 Register Settings
	{0xfe, 0x10}, // System Reset
	{0xfe, 0x00}, // System Reset
	{0xfc, 0x8e}, // PLL Enable
	{0xfe, 0x00}, // System Reset
	{0xfe, 0x00}, // System Reset
	{0xfe, 0x00}, // System Reset
	{0xfe, 0x00}, // System Reset
	{0xfc, 0x88}, // PLL Enable
	{0xfe, 0x10}, // System Reset
	{0xfe, 0x00}, // System Reset
	{0xfc, 0x8e}, // PLL Enable

	//Page 4 Register Settings
	{0xfe, 0x04}, // System Reset
	{0xe0, 0x01}, 

	//Page 0 Register Settings
	{0xfe, 0x00}, // System Reset

	//Page 1 Register Settings
	{0xfe, 0x01}, // System Reset
	{0x53, 0x54}, 
	{0x87, 0x53}, 
	{0x89, 0x03}, 

	//Page 0 Register Settings
	{0xfe, 0x00}, // System Reset
	{0xb0, 0x74}, 
	{0xb1, 0x04},{0xb2, 0x00}, // Digital Gain H/L 
	{0xb6, 0x00}, // Analog Gain [4:0]

	//Page 4 Register Settings
	{0xfe, 0x04}, // System Reset
	{0xd8, 0x00}, 

	{0xc0, 0x40},{0xc0, 0x00},{0xc0, 0x00},{0xc0, 0x00},
	{0xc0, 0x60},{0xc0, 0x00},{0xc0, 0xc0},{0xc0, 0x2a},
	{0xc0, 0x80},{0xc0, 0x00},{0xc0, 0x00},{0xc0, 0x40},
	{0xc0, 0xa0},{0xc0, 0x00},{0xc0, 0x90},{0xc0, 0x19},
	{0xc0, 0xc0},{0xc0, 0x00},{0xc0, 0xD0},{0xc0, 0x2F},
	{0xc0, 0xe0},{0xc0, 0x00},{0xc0, 0x90},{0xc0, 0x39},
	{0xc0, 0x00},{0xc0, 0x01},{0xc0, 0x20},{0xc0, 0x04},
	{0xc0, 0x20},{0xc0, 0x01},{0xc0, 0xe0},{0xc0, 0x0f},
	{0xc0, 0x40},{0xc0, 0x01},{0xc0, 0xe0},{0xc0, 0x1a},
	{0xc0, 0x60},{0xc0, 0x01},{0xc0, 0x20},{0xc0, 0x25},
	{0xc0, 0x80},{0xc0, 0x01},{0xc0, 0xa0},{0xc0, 0x2c},
	{0xc0, 0xa0},{0xc0, 0x01},{0xc0, 0xe0},{0xc0, 0x32},
	{0xc0, 0xc0},{0xc0, 0x01},{0xc0, 0x20},{0xc0, 0x38},
	{0xc0, 0xe0},{0xc0, 0x01},{0xc0, 0x60},{0xc0, 0x3c},
	{0xc0, 0x00},{0xc0, 0x02},{0xc0, 0xa0},{0xc0, 0x40},
	{0xc0, 0x80},{0xc0, 0x02},{0xc0, 0x18},{0xc0, 0x5c},

	//Page 0 Register Settings
	{0xfe, 0x00}, // System Reset
	{0x9f, 0x10}, 

	//Page 0 Register Settings
	{0xfe, 0x00}, // System Reset
	{0x26, 0x20}, 

	//Page 1 Register Settings
	{0xfe, 0x01}, // System Reset
	{0x40, 0x22}, // Offset level
	{0x46, 0x7f}, 
	{0x49, 0x0f}, 
	{0x4a, 0xf0}, 

	//Page 4 Register Settings
	{0xfe, 0x04}, // System Reset
	{0x14, 0x80}, 
	{0x15, 0x80}, 
	{0x16, 0x80}, 
	{0x17, 0x80}, 

	//Page 1 Register Settings
	{0xfe, 0x01}, // System Reset
	{0x41, 0x20}, 
	{0x4c, 0x00}, 
	{0x4d, 0x0c}, 
	{0x44, 0x08}, 
	{0x48, 0x03}, 

	//Page 1 Register Settings
	{0xfe, 0x01}, // System Reset
	{0x90, 0x01}, 
	{0x91, 0x00},{0x92, 0x06}, // OUT_WINDOW_Y1 [10:0]
	{0x93, 0x00},{0x94, 0x05}, // OUT_WINDOW_X1 [10:0]
	{0x95, 0x04},{0x96, 0xb0}, // OUT_WINDOW_HEIGHT [10:0]
	{0x97, 0x06},{0x98, 0x40}, // OUT_WINDOW_WIDTH [10:0]

	//Page 3 Register Settings
	{0xfe, 0x03}, // System Reset
	{0x01, 0x23}, // DPHY_EN
	{0x02, 0x57}, // MIPI_DIFF
	{0x03, 0xce}, // LANE_MODE
	{0x04, 0x48}, 
	{0x11, 0x2b}, // RAW10 data type
	{0x12, 0xd0}, // Line word count [7:0]
	{0x13, 0x07}, // Line word count [15:8]
	{0x15, 0x00}, // CLK_LANE_MODE
	{0x21, 0x10}, // LPX_SET
	{0x22, 0x05}, // HS_PREPARE_SET
	{0x23, 0x20}, // HS_ZERO_SET
	{0x25, 0x20}, // HS_POST_SET
	{0x26, 0x08}, // HS_TRAIL_SET
	{0x29, 0x06}, // HS_PREPARE
	{0x2a, 0x0a}, // HS_ZERO
	{0x2b, 0x08}, // HS_EXIT

	//Page 1 Register Settings
	{0xfe, 0x01}, // System Reset
	{0x8c, 0x10}, // Test Pattern

	//Page 0 Register Settings
	{0xfe, 0x00}, // System Reset
	{0x3e, 0x91},
};

static struct gc02m1_gain_config g_gc02m1_gain_config[] = {
	{0x00, 0x00, 0x01, 0x00, 0x30, 0x1e, 0x5C, 64},
	{0x00, 0x20, 0x01, 0x0B, 0x30, 0x1e, 0x5C, 75},
	{0x00, 0x01, 0x01, 0x19, 0x30, 0x1d, 0x5B, 89},
	{0x00, 0x21, 0x01, 0x2A, 0x30, 0x1e, 0x5C, 106},
	{0x00, 0x02, 0x02, 0x00, 0x30, 0x1e, 0x5C, 128},
	{0x00, 0x22, 0x02, 0x17, 0x30, 0x1d, 0x5B, 151},
	{0x00, 0x03, 0x02, 0x33, 0x20, 0x16, 0x54, 179},
	{0x00, 0x23, 0x03, 0x14, 0x20, 0x17, 0x55, 212},
	{0x00, 0x04, 0x04, 0x00, 0x20, 0x17, 0x55, 256},
	{0x00, 0x24, 0x04, 0x2F, 0x20, 0x19, 0x57, 303},
	{0x00, 0x05, 0x05, 0x26, 0x20, 0x19, 0x57, 358},
	{0x00, 0x25, 0x06, 0x28, 0x20, 0x1b, 0x59, 424},
	{0x00, 0x0c, 0x08, 0x00, 0x20, 0x1d, 0x5B, 512},
	{0x00, 0x2C, 0x09, 0x1E, 0x20, 0x1f, 0x5D, 606},
	{0x00, 0x0D, 0x0B, 0x0C, 0x20, 0x21, 0x5F, 716},
	{0x00, 0x2D, 0x0D, 0x11, 0x20, 0x24, 0x62, 849},
	{0x00, 0x1C, 0x10, 0x00, 0x20, 0x26, 0x64, 1024},
};

#define SLAVE_ADDR_NUM 2
#define SLAVE_ADDR_0 0x37	//0x6e(ID_SEL=0,default
#define SLAVE_ADDR_1 0x10	//0x20(ID_SEL=1)

uint32_t slave_addr_list[SLAVE_ADDR_NUM] = { SLAVE_ADDR_0, SLAVE_ADDR_1 };
uint32_t real_slave_addr = SLAVE_ADDR_0;

static int gc02m1_get_info(uint32_t isp_id, struct rts_isp_sensor_info *info)
{
	int i;
	struct rts_isp_snr_pwr *up = &info->power_up;
	struct rts_isp_snr_pwr *down = &info->power_down;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	info->modes.mode[0].hdr = LINEAR_MODE;
	info->modes.mode[0].size.w = 1600;
	info->modes.mode[0].size.h = 1200;
	info->modes.mode[0].fps = g_gc02m1_fps_info[0].fps;
	info->modes.num = 1;

	info->i2c.i2c_id = SLAVE_ADDR_0;
	info->i2c.addr_len = 1;
	info->i2c.data_len = 1;

	//g_status->hdr = LINEAR_MODE; //LINEAR_MODE, HDR_MODE
	info->cur_hdr_mode = g_status->hdr;
	
	i = 0;
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_LOW, 0);
	set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 0);
	set_power_item(&up->items[i++], SNR_HCLK, 0, 1000);
	set_power_item(&up->items[i++], SNR_HCLK, CLK_24M, 1000);
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_HIGH, 1000);
	set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_HIGH, 1000);
	up->num = i;

	i = 0;
	set_power_item(&down->items[i++], SNR_RST_GPIO, GPIO_LOW, 0);
	set_power_item(&down->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 0);
	set_power_item(&down->items[i++], SNR_HCLK, 0, 5000);
	down->num = i;

	return RTS_ISP_OK;
}

static const struct fps_info *gc02m1_get_fps_info(uint16_t fps)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(g_gc02m1_fps_info); i++)
		if (fps == g_gc02m1_fps_info[i].fps)
			break;
	if (i == ARRAY_SIZE(g_gc02m1_fps_info))
		return NULL;

	return &g_gc02m1_fps_info[i];
}

static int gc02m1_get_init_info(uint32_t isp_id,
				const struct rts_isp_sensor_mode *mode,
				struct rts_isp_sensor_init_info *info)
{
	const struct fps_info *fps_info;
	struct gc02m1_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	status->hdr = mode->hdr;

	fps_info = gc02m1_get_fps_info(mode->fps);
	if (!fps_info)
		return -RTS_ISP_EINVAL;


	set_init_i2c_regs(info->sensor_regs[0], g_gc02m1_i2c_init_regs, 2000);

	info->interface.interface = SNR_INTERFACE_MIPI;
	info->interface.mipi.lanes = MIPI_LANE0;
	info->interface.mipi.hs_term = 0x6;
	info->interface.type = RAW_SENSOR;
	info->interface.bit_depth = SNR_10BIT;
	info->mipi_behavor = NONE_HDR;

	info->size.w = 1600;
	info->size.h = 1200;
	info->start.x = 0;
	info->start.y = 0;

	info->hts = fps_info->hts;
	info->pclk = fps_info->clk;
	info->min_vts = 1268;
	info->max_vts = 16383;

	status->exp_step = 1e6 * info->hts / info->pclk; /* us */
	status->min_vts = info->min_vts;
	status->last_exposure = 0;
	status->last_gain = 0;
	return RTS_ISP_OK;
}

static int gc02m1_start(uint32_t isp_id)
{
	struct gc02m1_status *status;
	struct rts_isp_i2c_reg reg;
	int ret;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	status->last_exposure = 0;
	status->last_gain = 0;

	return RTS_ISP_OK;
}

static int gc02m1_get_exposure_range(uint32_t isp_id, uint32_t vts,
				     float ratio[RTS_ISP_HDR_CHAN_MAX - 1],
				     float min_exposure[RTS_ISP_HDR_CHAN_MAX],
				     float max_exposure[RTS_ISP_HDR_CHAN_MAX])
{
	struct gc02m1_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	min_exposure[0] = status->exp_step;
	max_exposure[0] = (vts - 0) * status->exp_step;

	return RTS_ISP_OK;
}

static uint16_t get_sensor_gain_reg(float fgain, struct gc02m1_status *status)
{
	int i;
	uint16_t gain = fgain * 64;

	if (gain >= 1024) {
		gain = 1024;
		status->num = 16;
	} else {
		for (i = 0; i < ARRAY_SIZE(g_gc02m1_gain_config) - 1; i++) {
			if (gain >= g_gc02m1_gain_config[i].value &&
			    gain < g_gc02m1_gain_config[i + 1].value) {
				gain = g_gc02m1_gain_config[i].value;
				status->num = i;
				break;
			}
		}
	}
	return gain;
}

static float get_sensor_real_gain(uint16_t reg_value)
{
	return reg_value / 64.0f;
}

static int gc02m1_get_tuned_again(uint32_t isp_id,
				  float again[RTS_ISP_HDR_CHAN_MAX])
{
	int gain_reg;
	struct gc02m1_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !again)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	gain_reg = get_sensor_gain_reg(again[0], status);
	again[0] = get_sensor_real_gain(gain_reg);

	return RTS_ISP_OK;
}

static int gc02m1_get_tuned_dgain(uint32_t isp_id,
				  float dgain[RTS_ISP_HDR_CHAN_MAX])
{
	if (isp_id >= SUPPORTED_ISP_NUM || !dgain)
		return -RTS_ISP_EINVAL;

	dgain[0] = 1.0f;

	return RTS_ISP_OK;
}

static int gc02m1_get_exposure_gain_info(uint32_t isp_id,
					 const struct rts_isp_sensor_exp_gain *exp_gain,
					 struct rts_isp_sync_regs *regs)
{
	int i;
	uint32_t vts;
	uint16_t exposure_rows;
	uint16_t analog_gain;
	uint16_t dig_gain;
	float total_gain;
	struct gc02m1_status *status;
	struct rts_isp_sync_reg *reg;

	if (isp_id >= SUPPORTED_ISP_NUM || !exp_gain || !regs)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	vts = exp_gain->vts;
	reg = regs->reg;

	i = 0;
	/*
	 * GC02M1 timing/gain registers are all on page 0.
	 * Shutter    : P0:0x03[13:8] + P0:0x04[7:0]
	 * Analog gain: P0:0xb6[4:0]
	 * Dig  gain  : P0:0xb1[15:8] + P0:0xb2[7:0]
	 * Frame len  : P0:0x41[13:8] + P0:0x42[7:0]
	 */
	set_sync_i2c(&reg[i++], 0xfe, 0x00);

	if (abs(status->last_exposure - exp_gain->exposure[0]) > 0.001f) {
		exposure_rows = exp_gain->exposure[0] / status->exp_step + 0.5f;
		set_sync_i2c(&reg[i++], 0x03, exposure_rows >> 8);
		set_sync_i2c(&reg[i++], 0x04, exposure_rows & 0xff);
		status->last_exposure = exp_gain->exposure[0];
	}

	/* total requested gain (analog x digital), same convention as the LUT */
	total_gain = exp_gain->analog_gain[0] * exp_gain->digital_gain[0];
	if (total_gain < 1.0f) {
		total_gain = 1.0f;
	}
	if (abs(status->last_gain - total_gain) > 0.001f) {
		/*
		 * Split total gain as analog (0xb6) x digital (0xb1/0xb2).
		 * Analog gain register is 5 bits (1..31); keep the integer part there
		 * and push the remaining ratio into the 12-bit digital gain register
		 * starting from its 1.0x default (0x0400).
		 */
		analog_gain = (uint16_t)total_gain;
		if (analog_gain < 1) {
			analog_gain = 1;
		}
		if (analog_gain > 31) {
			analog_gain = 31;
		}
		dig_gain = (uint16_t)(total_gain / (float)analog_gain * 0x400);
		if (dig_gain < 0x400) {
			dig_gain = 0x400;
		}
		if (dig_gain > 0xfff) {
			dig_gain = 0xfff;
		}
		set_sync_i2c(&reg[i++], 0xb6, analog_gain);
		set_sync_i2c(&reg[i++], 0xb1, dig_gain >> 8);
		set_sync_i2c(&reg[i++], 0xb2, dig_gain & 0xff);
		status->last_gain = total_gain;
	}

	set_sync_i2c(&reg[i++], 0x41, vts >> 8);
	set_sync_i2c(&reg[i++], 0x42, vts & 0xff);

	regs->num = i;

	return RTS_ISP_OK;
}

static int gc02m1_set_mirror_flip(uint32_t isp_id,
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

	switch(bySnrImgDir)//
	{
	case 0: //normal
	default:
		set_sync_i2c(&reg[i++], 0xfe, 0x00);
		set_sync_i2c(&reg[i++], 0x17, 0x80);
	break;
	case 1: 	// Mirror
		set_sync_i2c(&reg[i++], 0xfe, 0x00);
		set_sync_i2c(&reg[i++], 0x17, 0x81);
	break;
	case 2: 		// VFlip
		set_sync_i2c(&reg[i++], 0xfe, 0x00);
		set_sync_i2c(&reg[i++], 0x17, 0x82);
	break;
	case 3: 	// Rotate
		set_sync_i2c(&reg[i++], 0xfe, 0x00);
		set_sync_i2c(&reg[i++], 0x17, 0x83);
	break;
	}
	mf_info->regs.num = i;

	return RTS_ISP_OK;
}

static int gc02m1_check(uint32_t isp_id)
{
	int ret;
	int id;
	struct rts_isp_i2c_reg reg;

    rts_isp_sensor_access_prepare();

	reg.addr = 0xf0;
	ret = rts_isp_read_sensor_reg(isp_id, &reg);
	if (ret)
		return ret;

	id = reg.data << 8;

	reg.addr = 0xf1;
	ret = rts_isp_read_sensor_reg(isp_id, &reg);
	
	rts_isp_sensor_access_unprepare();
	
	if (ret)
		return ret;

	id |= reg.data;

	if (id == 0x02e0)
		return RTS_ISP_OK;
	else
		return -RTS_ISP_EINVAL;
}

static int gc02m1_get_slave_addr_num(uint32_t isp_id)
{
	return SLAVE_ADDR_NUM;
}


static const struct rts_isp_sensor_ops gc02m1_ops = {
	.ops_version = SENSOR_OPS_VERSION,
	.name = "gc02m1",
	.get_info = gc02m1_get_info,
	.get_init_info = gc02m1_get_init_info,
	.start = gc02m1_start,
	.get_exposure_range = gc02m1_get_exposure_range,
	.get_tuned_again = gc02m1_get_tuned_again,
	.get_tuned_dgain = gc02m1_get_tuned_dgain,
	.get_exposure_gain_info = gc02m1_get_exposure_gain_info,
	.set_mirror_flip = gc02m1_set_mirror_flip,
	.check = gc02m1_check,
	.get_slave_addr_num = gc02m1_get_slave_addr_num,
};

const struct rts_isp_sensor_ops *rts_isp_get_sensor_ops(void)
{
	return &gc02m1_ops;
}
