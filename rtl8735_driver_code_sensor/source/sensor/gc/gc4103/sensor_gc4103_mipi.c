/*
 * Realtek Semiconductor Corp.
 * Copyright (C) 2017 Grant Shen <grant_shen@realsil.com.cn>
 * Copyright (C) 2019 Sherry Cheng <sherry_cheng@realsil.com.cn>
 */

#include <stdio.h>
#include <platform_conf.h>
#include "rts_isp_sensor_lib.h"
#include <sensor_entry.h>
#include <isp_reg_lib.h>


//#define DEBUG
#ifdef DEBUG
#define debug(fmt, ...) printf(fmt, ##__VA_ARGS__)
#else
#define debug(fmt, ...)
#endif

#define SUPPORTED_ISP_NUM 1
#define RTS_ISP_HDR_CHAN_MAX 2
#define AE_MAX_SHORT_EXP_BASE 154		/* VHDR mode min interval between long exposure and short exposure frame (long exp + short exp) */
//#define SENSOR_GAIN_FULL 1
//#define ORIENTATION 0					/* Default sensor mirror and flip mode => 0:default, 1:rotate180 */
#define SENSOR_MIN_EXP_LINE 8.0
#define SENSOR_MIN_EXP_LINE_VHDR_OFF 1.0

#define ANALOG_GAIN_MAX_RATIO (float)16.64

#define ARRAY_SIZE(array) (sizeof(array) / sizeof(array[0]))
#define abs(x) ((x) >= 0 ? (x) : -(x))

struct fps_info {
	float fps;
	uint32_t hts;
	uint32_t vts;
	uint32_t clk;
};

struct gc4103_status {
	enum rts_isp_sensor_hdr_mode hdr;
	uint16_t min_vts;
	uint16_t last_vts;
	uint16_t gain_reg_num;
	uint16_t last_gain_reg_num;
	float exp_step;
	float last_exposure[2];
};

struct gc4103_gain_config_linear {
	uint8_t linear_reg_0914;
	uint8_t linear_reg_0915;
	uint8_t linear_reg_0225;
	uint8_t linear_reg_0e67;
	uint8_t linear_reg_0e68;
	uint8_t linear_reg_0242;
	uint16_t linear_gain_value;
};
struct gc4103_gain_config_hdr {
	uint8_t hdr_reg_0914;
	uint8_t hdr_reg_0915;
	uint8_t hdr_reg_0916;
	uint8_t hdr_reg_0917;
	uint8_t hdr_reg_0225;
	uint8_t hdr_reg_0e68;
	uint8_t hdr_reg_0e67;
	uint8_t hdr_reg_0242;
	uint8_t hdr_reg_031d;
	uint8_t hdr_reg_0e28;
	uint8_t hdr_reg_031d_2;
	uint16_t hdr_gain_value;
};

static struct gc4103_status g_status[SUPPORTED_ISP_NUM] = {[0].hdr = LINEAR_MODE};

static const struct fps_info g_gc4103_fps_info_linear[] = {
	{25.0f, 3200, 2480, 198400000},
};
static const struct fps_info g_gc4103_fps_info_hdr[] = {
//	{12.5f, 4800, 2150, 129000000},
	{15.0f, (2418*2), 2150, 156000000},
};


static struct rts_isp_i2c_reg g_gc4103_i2c_init_regs_linear[] = {
	//version:v2.2.1
	//<MODE_1 type="00_GC4103_MIPI2L_24M_2056x2056_30fps_raw10_linear">
	//mclk	24 Mhz
	//mipi 992 Mbps/lane
	//vts = 2480
	//window 2056กั2056
	//row time=16.13us
	//bayer order  rggb
	{0x03fe,0xf0},
	{0x03fe,0x00},
	{0x03fe,0x10},
	{0x0938,0x01},
	{0x0360,0xfd},
	{0x091b,0x1a},
	{0x091c,0x18},
	{0x091e,0x00},
	{0x091d,0x06},
	{0x091f,0x7c},//81
	{0x0920,0xa1},
	{0x0922,0x3a},
	{0x0923,0x10},
	{0x0928,0x00},
	{0x0934,0xb7},
	{0x0935,0x06},
	{0x0936,0x00},
	{0x0937,0x7c},//81
	{0x031b,0x00},
	{0x031c,0x4f},
	{0x031e,0x00},
	{0x03e0,0x00},
	{0x0314,0x10},
	{0x0219,0x47},
	{0x022b,0x10},
	{0x0259,0x08},
	{0x025a,0x44},
	{0x025b,0x10},
	{0x0340,0x09},//08	2480	//2150
	{0x0341,0xb0},//66
	{0x0342,0x03},
	{0x0343,0xe8},
	{0x0346,0x00},
	{0x0347,0x40},
	{0x0348,0x08},
	{0x0349,0x20},
	{0x034a,0x08},
	{0x034b,0x20},
	{0x070c,0x9f},
	{0x070d,0x00},
	{0x070e,0x5c},
	{0x070f,0x09},
	{0x0053,0x05},
	{0x0099,0x0c},//10
	{0x009b,0x0c},//10
	{0x0094,0x08},
	{0x0095,0x08},//00
	{0x0096,0x08},
	{0x0097,0x08},//00
	{0x0e4c,0x3c},
	{0x0902,0x0b},
	{0x0903,0x15},
	{0x0904,0x14},
	{0x0907,0x14},
	{0x0908,0x15},
	{0x090e,0x26},
	{0x090f,0x15},
	{0x0244,0x76},
	{0x0724,0x0c},
	{0x0727,0x0c},
	{0x072a,0x18},
	{0x072b,0x19},
	{0x0709,0x40},
	{0x0719,0x40},
	{0x0912,0x01},
	{0x0913,0x00},
	{0x0e66,0x10},
	{0x0e69,0x80},
	{0x0e6a,0xc0},
	{0x0e6b,0x02},
	{0x0223,0x00},
	{0x0e81,0x02},
	{0x0e30,0x00},
	{0x0e33,0x80},
	{0x0242,0x65},
	{0x0361,0xbc},
	{0x0362,0x0f},
	{0x0e34,0x04},
	{0x0e47,0x55},
	{0x0e61,0x0d},
	{0x0e62,0x0d},
	{0x023a,0x05},
	{0x0e64,0x0c},
	{0x0e20,0x0c},
	{0x0e6e,0x50},
	{0x0e6f,0x58},
	{0x0e70,0x24},
	{0x0e71,0x28},
	{0x0e28,0x38},
	{0x0e4d,0x80},
	{0x0245,0x08},
	{0x0240,0x06},
	{0x0e63,0x06},
	{0x0236,0x02},
	{0x0261,0x60},
	{0x0262,0x28},
	{0x0072,0x00},
	{0x0074,0x01},
	{0x0087,0x53},
	{0x0704,0x07},
	{0x0705,0x28},
	{0x0706,0x02},
	{0x0715,0x28},
	{0x0716,0x02},
	{0x0708,0xc0},
	{0x0718,0xc0},
	{0x0076,0x01},
	{0x021a,0x10},
	{0x0052,0x02},
	{0x0448,0x06},
	{0x0449,0x04},
	{0x044a,0x04},
	{0x044b,0x06},
	{0x044c,0x78},
	{0x044d,0x7a},
	{0x044e,0x7a},
	{0x044f,0x78},
	{0x0046,0x30},
	{0x0002,0xa9},
	{0x0005,0x83},
	{0x0006,0x83},
	{0x001a,0x83},
	{0x0075,0x65},
	{0x0202,0x01},
	{0x0203,0xe0},
	{0x0914,0x01},
	{0x0915,0x00},
	{0x0225,0x00},
	{0x0e67,0x0f},
	{0x0e68,0x0f},
	{0x0089,0x03},
	{0x0144,0x00},
	{0x0122,0x08},
	{0x0123,0x27},
	{0x0126,0x0a},
	{0x0129,0x08},
	{0x012a,0x0d},
	{0x012b,0x0a},
	{0x0180,0x46},
	{0x0181,0x30},
	{0x0185,0x01},
	{0x0106,0x38},
	{0x010d,0x0a},
	{0x010e,0x0a},//00
	{0x0111,0x2b},
	{0x0112,0x0a},
	{0x0113,0x0a},
	{0x0114,0x01},
	{0x0100,0x09},
	{0x0221,0x05},
	{0x023b,0x13},
	{0x0352,0x70},
	{0x0357,0x00},
	{0x0b00,0x40},
	{0x08ef,0x01},
	{0x03fe,0x00},
	{0x031f,0x01},
	{0x031f,0x00},
	{0x0318,0x0e},
	{0x0a67,0x80},
	{0x0a50,0x41},
	{0x0a51,0x41},
	{0x0a52,0x41},
	{0x0a54,0x26},
	{0x0a55,0x26},
	{0x0a4e,0x0c},
	{0x0a4f,0x0c},
	{0x0a65,0x17},
	{0x0a53,0x00},
	{0x0a98,0x04},
	{0x05be,0x00},
	{0x05a9,0x01},
	{0x0a67,0x80},
	{0x0a88,0x20},
	{0x0a89,0x08},
	{0x0a8a,0x20},
	{0x0a8b,0x08},
	{0x0028,0x08},
	{0x0029,0x20},
	{0x002a,0x08},
	{0x002b,0x20},
	{0x0023,0x00},
	{0x0024,0x01},
	{0x0025,0x38},
	{0x0a70,0x07},
	{0x0a73,0xe0},
	{0x0a80,0x7b},
	{0x0a82,0x00},
	{0x0a83,0x80},
	{0x0a5a,0x80},
	//sleep 20
	{0x05be,0x01},
	{0x0a70,0x00},
	{0x0080,0x02},
	{0x0021,0x40},
	{0x0a67,0x00},
};

static struct rts_isp_i2c_reg g_gc4103_i2c_init_regs_hdr[] = {
	//version:020ad5
	//<MODE_1 type="05_GC4103_MIPI4L_24M_2056x2056_15fps_raw10_HDR">
	//<RESOLUTION width="2056" height="2056"/>
	//mclk  24 Mhz
	//mipi 390 Mbps/lane
	//vts = 2150
	//window 2048กั2048
	//row time = 15.504us
	//bayer order  rggb	
	{0x03fe,0xf0},
	{0x03fe,0x00},
	{0x03fe,0x10},
	{0x0938,0x01},
	{0x0360,0xfd},
	{0x091b,0x1a},
	{0x091c,0x00},
	{0x091e,0x01},
	{0x091d,0x16},
	{0x091f,0xae},
	{0x0920,0x21},//a1
	{0x0922,0x1a},//3a
	{0x0923,0x10},
	{0x0928,0x01},
	{0x0934,0xb7},
	{0x0935,0x16},
	{0x0936,0x00},
	{0x0937,0xc3},
	{0x031b,0x00},
	{0x031c,0x4f},
	{0x031e,0x00},
	{0x03e0,0x00},
	{0x0314,0x10},
	{0x0219,0x47},
	{0x022b,0x10},
	{0x0259,0x08},
	{0x025a,0x44},
	{0x025b,0x10},
	{0x0340,0x08},
	{0x0341,0x66},
	{0x0342,0x02},
	{0x0343,0x71},
	{0x0346,0x00},
	{0x0347,0x40},
	{0x0348,0x08},
	{0x0349,0x20},
	{0x034a,0x08},
	{0x034b,0x20},
	{0x070c,0x9f},
	{0x070d,0x00},
	{0x070e,0x5c},
	{0x070f,0x09},
	{0x0e4c,0x3e}, //3c
	{0x0902,0x0b},
	{0x0903,0x15},
	{0x0904,0x14},
	{0x0907,0x14},
	{0x0908,0x15},
	{0x090e,0x26},
	{0x090f,0x15},
	{0x0244,0x76},
	{0x0724,0x0c},
	{0x0727,0x0c},
	{0x072a,0x18},
	{0x072b,0x19},
	{0x0709,0x40},
	{0x0719,0x40},
	{0x0912,0x03}, //01
	{0x0913,0x00},
	{0x0e66,0x10},
	{0x0e69,0x80},
	{0x0e6a,0xc0},
	{0x0e6b,0x02},
	{0x0223,0x00},
	{0x0e81,0x02},
	{0x0e30,0x00},
	{0x0e33,0x80},
	{0x0242,0x35}, //65
	{0x0243,0x08},	  
	{0x0361,0xbc},
	{0x0362,0x0f},
	{0x0e34,0x04},
	{0x0e47,0x55},
	{0x0e61,0x1a},
	{0x0e62,0x1a},
	{0x023a,0x05},
	{0x0e64,0x0c},
	{0x0e20,0x0c},
	{0x0e6e,0x50},
	{0x0e6f,0x58},
	{0x0e70,0x24},
	{0x0e71,0x28},
	{0x0e28,0x68}, //48
	{0x0e4d,0x80},
	{0x0245,0x08},
	{0x0240,0x06},
	{0x0e63,0x06},
	{0x0236,0x02},
	{0x0261,0x60},
	{0x0262,0x28},
	{0x0072,0x00},
	{0x0074,0x01},
	{0x0087,0x53},
	{0x0704,0x07},
	{0x0705,0x28},
	{0x0706,0x02},
	{0x0715,0x28},
	{0x0716,0x02},
	{0x0708,0xc0},
	{0x0718,0xc0},
	{0x0076,0x01},
	{0x021a,0x10},
	{0x0052,0x02},
	{0x0448,0x06},
	{0x0449,0x04},
	{0x044a,0x04},
	{0x044b,0x06},
	{0x044c,0x78},
	{0x044d,0x7a},
	{0x044e,0x7a},
	{0x044f,0x78},
	{0x0046,0x30},
	{0x0002,0xa9},
	{0x0005,0x83},
	{0x0006,0x83},
	{0x001a,0x83},
	{0x0075,0x65},
	{0x0202,0x01},
	{0x0203,0xe0},
	{0x0914,0x03}, //01
	{0x0915,0x00},
	{0x0916,0x03}, //01
	{0x0917,0x00},
	{0x0225,0x00},
	{0x0e67,0x11},
	{0x0e68,0x11},
	{0x0053,0x05},
	{0x0099,0x0c},
	{0x009b,0x0c},
	{0x0094,0x08},
	{0x0095,0x08},
	{0x0096,0x08},
	{0x0097,0x08},
	{0x0089,0x03},
	{0x0144,0x00},
	{0x0121,0x07},
	{0x0122,0x08},
	{0x0123,0x27},
	{0x0126,0x08}, //0a
	{0x0129,0x06}, //08
	{0x012a,0x09}, //0d
	{0x012b,0x0a},
	{0x0180,0x46},
	{0x0181,0xf0},
	{0x0185,0x01},
	{0x0106,0x38},
	{0x010d,0x0a},
	{0x010e,0x0a},
	{0x0111,0x2b},
	{0x0112,0x0a},
	{0x0113,0x0a},
	{0x0114,0x03},
	{0x0100,0x09},
	{0x0221,0x05},
	{0x023b,0x13},
	{0x0352,0x70},
	{0x0357,0x00},
	{0x0b00,0x40},
	{0x0222,0x41},
	{0x023f,0x10},	 
	{0x0107,0x89},
	{0x0919,0x02},
	{0x023b,0x02},
	{0x0450,0x06},
	{0x0451,0x04},
	{0x0452,0x04},
	{0x0453,0x06},
	{0x0454,0x78},
	{0x0455,0x7a},
	{0x0456,0x7a},
	{0x0457,0x78},
	{0x08ef,0x01},
	{0x03fe,0x00},
	{0x031f,0x01},
	{0x031f,0x00},
	{0x0318,0x0e},
	{0x0a67,0x80},
	{0x0a50,0x41},
	{0x0a51,0x41},
	{0x0a52,0x41},
	{0x0a54,0x26},
	{0x0a55,0x26},
	{0x0a4e,0x0c},
	{0x0a4f,0x0c},
	{0x0a65,0x17},
	{0x0a53,0x00},
	{0x0a98,0x04},
	{0x05be,0x00},
	{0x05a9,0x01},
	{0x0a67,0x80},
	{0x0a88,0x20},
	{0x0a89,0x08},
	{0x0a8a,0x90},
	{0x0a8b,0x0a},
	{0x0028,0x0a},
	{0x0029,0x90},
	{0x002a,0x08},
	{0x002b,0x20},
	{0x0023,0x00},
	{0x0024,0x01},
	{0x0025,0x38},
	{0x0a70,0x07},
	{0x0a73,0xe0},
	{0x0a80,0x7b},
	{0x0a82,0x00},
	{0x0a83,0x80},
	{0x0a5a,0x80},
	//sleep 20
	{0x05be,0x01},
	{0x0a70,0x00},
	{0x0080,0x02},
	{0x0021,0x40},
	{0x0a67,0x00},


};

static struct gc4103_gain_config_linear g_gc4103_gain_config_linear[] = {
/*Sensor REG addrss*/

  //0x914, 0x915, 0x225, 0xe67, 0xe68, 0x242                |  CG |    Gain |Again dB|
	{ 0x01, 0x00, 0x04, 0x11, 0x11, 0x65, 64},	//| LCG |   1.000 |  0.000 |
	{ 0x01, 0x05, 0x04, 0x11, 0x11, 0x65, 75},	//| LCG |   1.176 |  1.408 |
	{ 0x21, 0x09, 0x04, 0x12, 0x12, 0x65, 87},	//| LCG |   1.362 |  2.682 |
	{ 0xb1, 0x0C, 0x04, 0x12, 0x12, 0x65, 104},	//| LCG |   1.637 |  4.279 |
	{ 0x01, 0x00, 0x00, 0x11, 0x11, 0x65, 131},	//| HCG |   2.048 |  6.227 |
	{ 0x01, 0x05, 0x00, 0x11, 0x11, 0x65, 158},	//| HCG |   2.475 |  7.871 |
	{ 0x21, 0x09, 0x00, 0x12, 0x12, 0x65, 188},	//| HCG |   2.944 |  9.379 |
	{ 0xb1, 0x0C, 0x00, 0x12, 0x12, 0x65, 223},	//| HCG |   3.491 | 10.859 |
	{ 0x03, 0x00, 0x00, 0x12, 0x12, 0x65, 270},	//| HCG |   4.230 | 12.526 |
	{ 0x03, 0x05, 0x00, 0x12, 0x12, 0x65, 318},	//| HCG |   4.983 | 13.950 |
	{ 0x23, 0x09, 0x00, 0x14, 0x14, 0x65, 374},	//| HCG |   5.847 | 15.338 |
	{ 0xb3, 0x0C, 0x00, 0x15, 0x15, 0x65, 444},	//| HCG |   6.941 | 16.829 |
	{ 0x03, 0x10, 0x00, 0x16, 0x16, 0x65, 533},	//| HCG |   8.329 | 18.412 |
	{ 0x05, 0x05, 0x00, 0x16, 0x16, 0x65, 636},	//| HCG |   9.943 | 19.950 |
	{ 0x25, 0x09, 0x00, 0x17, 0x17, 0x65, 757},	//| HCG |  11.834 | 21.462 |
	{ 0xb5, 0x0C, 0x00, 0x18, 0x18, 0x65, 892},	//| HCG |  13.948 | 22.890 |
	{ 0x05, 0x10, 0x00, 0x1a, 0x1a, 0x65, 1065},//| HCG |  16.655 | 24.431 |
};

static struct gc4103_gain_config_hdr g_gc4103_gain_config_hdr[] = {
/*Sensor REG addrss*/		 
  //0x914, 0x915, 0x916, 0x917, 0x225, 0xe68, 0xe67, 0x242, 0x31d, 0xe28, 0x31d   		    |  CG |    Gain |Again(dB)|
	{0x03, 0x00, 0x03, 0x00, 0x0c, 0x11, 0x11, 0x35, 0x3e, 0x68, 0x38, 64},		// | LCG |  1.000   |  0.000   |
	{0x03, 0x00, 0x03, 0x00, 0x00, 0x11, 0x11, 0x35, 0x3e, 0x68, 0x38, 132},	// | HCG |  2.064   |  6.295   |
	{0x04, 0x00, 0x04, 0x00, 0x00, 0x13, 0x13, 0x35, 0x3e, 0x68, 0x38, 189},	// | HCG |  2.959   |  9.422   |
	{0x05, 0x00, 0x05, 0x00, 0x00, 0x15, 0x15, 0x35, 0x3e, 0x68, 0x38, 265},	// | HCG |  4.149   | 12.358   |
	{0x06, 0x00, 0x06, 0x00, 0x00, 0x17, 0x17, 0x35, 0x3e, 0x68, 0x38, 380},	// | HCG |  5.942   | 15.497   |
	{0x07, 0x00, 0x07, 0x00, 0x00, 0x19, 0x19, 0x35, 0x3e, 0x34, 0x38, 534},	// | HCG |  8.347   | 18.431   |
	{0x04, 0x00, 0x04, 0x00, 0x03, 0x1a, 0x1a, 0x45, 0x3e, 0x34, 0x38, 749},	// | HCG | 11.709   | 21.370   |
	{0x05, 0x00, 0x05, 0x00, 0x03, 0x1b, 0x1b, 0x45, 0x3e, 0x34, 0x38, 1046},	// | HCG | 16.344   | 24.267   |
#if 0
	{0x06, 0x00, 0x06, 0x00, 0x03, 0x1c, 0x1c, 0x55, 0x3e, 0x34, 0x38, 1494},	// | HCG | 23.341   | 27.363   |
	{0x07, 0x00, 0x07, 0x00, 0x03, 0x1d, 0x1d, 0x65, 0x3e, 0x34, 0x38, 2091},	// | HCG | 32.667   | 30.282   |
#endif
};


static int gc4103_get_info(uint32_t isp_id, struct rts_isp_sensor_info *info)
{
	int i;
	struct rts_isp_snr_pwr *up = &info->power_up;
	struct rts_isp_snr_pwr *down = &info->power_down;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	i = 0;
	info->modes.mode[i].hdr = LINEAR_MODE;
	info->modes.mode[i].size.w = 2000;
	info->modes.mode[i].size.h = 2000;
	info->modes.mode[i].fps = g_gc4103_fps_info_linear[0].fps;
	i++;
	info->modes.mode[i].hdr = HDR_MODE;
	info->modes.mode[i].size.w = 2000;
	info->modes.mode[i].size.h = 2000;
	info->modes.mode[i].fps = g_gc4103_fps_info_hdr[0].fps;
	i++;

	info->modes.num = i;

	info->i2c.i2c_id = 0x31;
	info->i2c.addr_len = 2;
	info->i2c.data_len = 1;
	info->cur_hdr_mode = g_status->hdr;
	//g_status->hdr = LINEAR_MODE; //LINEAR_MODE, HDR_MODE
	

	i = 0;
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_LOW, 1);
	set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 1);
	set_power_item(&up->items[i++], SNR_HCLK, CLK_24M, 1000);
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_HIGH, 1000);
	set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 1000);
	up->num = i;
	i = 0;
	set_power_item(&down->items[i++], SNR_RST_GPIO, GPIO_LOW, 100);
	set_power_item(&down->items[i++], SNR_PWDN_GPIO, GPIO_HIGH, 100);
	set_power_item(&down->items[i++], SNR_HCLK, 0, 100);
	down->num = i;

	return RTS_ISP_OK;
}

static const struct fps_info *gc4103_get_fps_info(uint16_t fps, const struct rts_isp_sensor_mode *mode)
{
	int i;
	debug("@ gc4103_get_fps_info hdr = %d\n",mode->hdr);
	
	if (mode->hdr == HDR_MODE) {
		for (i = 0; i < ARRAY_SIZE(g_gc4103_fps_info_hdr); i++)
			if (fps <= g_gc4103_fps_info_hdr[i].fps)
				break;
		if (i == ARRAY_SIZE(g_gc4103_fps_info_hdr))
			return NULL;
		return &g_gc4103_fps_info_hdr[i];
	}
	else{
		for (i = 0; i < ARRAY_SIZE(g_gc4103_fps_info_linear); i++)
			if (fps <= g_gc4103_fps_info_linear[i].fps)
				break;
		if (i == ARRAY_SIZE(g_gc4103_fps_info_linear))
			return NULL;
		return &g_gc4103_fps_info_linear[i];

	}
}

static int gc4103_get_init_info(uint32_t isp_id,
				const struct rts_isp_sensor_mode *mode,
				struct rts_isp_sensor_init_info *info)
{
	const struct fps_info *fps_info;
	struct gc4103_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	//printf("gc4103 get fps %.1f init info\n", mode->fps);

	status = &g_status[isp_id];
	status->hdr = mode->hdr;

	fps_info = gc4103_get_fps_info(mode->fps,mode);
	if (!fps_info)
		return -RTS_ISP_EINVAL;
#ifdef _SENSOR_LOG_
	printf("fps: %u, pclk: %u, hts: %u\n", fps_info->fps, fps_info->clk, fps_info->hts);
#endif
	printf("gc4103_get_init_info fps: %f, hts: %d, mode:%d\n", fps_info->fps, fps_info->hts, mode->hdr);

	if (mode->hdr == HDR_MODE) {

		set_init_i2c_regs(info->sensor_regs[0], g_gc4103_i2c_init_regs_hdr, 0);

		info->interface.interface = SNR_INTERFACE_MIPI;
		info->interface.mipi.lanes = MIPI_LANE0 | MIPI_LANE1| MIPI_LANE2| MIPI_LANE3;
		info->interface.mipi.hs_term = 0x3;
		info->interface.type = RAW_SENSOR;
		info->interface.bit_depth = SNR_10BIT;
		info->interface.vhdr_start_line_tnr = 3;
		info->mipi_behavor = VC_HDR;

		info->size.w = 2056;
		info->size.h = 2056;
		info->start.x = 1;
		info->start.y = 0;

		info->hts = fps_info->hts;
		info->pclk = fps_info->clk;
		info->min_vts = status->min_vts = fps_info->vts;
		info->max_vts = 65536;

		status->exp_step = 1e6 * info->hts / 2 / info->pclk; /* us */	//15.5 us
		//info->exposure_step = status->exp_step;
	}
	else{
		set_init_i2c_regs(info->sensor_regs[0], g_gc4103_i2c_init_regs_linear, 0);
		//set_init_i2c_regs(info->sensor_regs[1], status->regs1, 0);

		info->interface.interface = SNR_INTERFACE_MIPI;
		info->interface.mipi.lanes = MIPI_LANE0 | MIPI_LANE1;
		info->interface.mipi.hs_term = 0x3;
		info->interface.type = RAW_SENSOR;
		info->interface.bit_depth = SNR_10BIT;
		info->mipi_behavor = NONE_HDR;

		info->size.w = 2048;
		info->size.h = 2048;
		info->start.x = 1;
		info->start.y = 0;

		info->hts = fps_info->hts;
		info->pclk = fps_info->clk;
		info->min_vts = status->min_vts = fps_info->vts;
		info->max_vts = 65536;

		status->exp_step = 1e6 * info->hts / info->pclk; /* us */	//16.129us
		//info->exposure_step = status->exp_step;
	}

	return RTS_ISP_OK;
}

static int gc4103_start(uint32_t isp_id)
{
	struct gc4103_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	status->last_exposure[0] = 0;
	status->last_exposure[1] = 0;

	return RTS_ISP_OK;
}

static int gc4103_get_exposure_range(uint32_t isp_id, uint32_t vts,
					 float ratio[RTS_ISP_HDR_CHAN_MAX - 1],
					 float min_exposure[RTS_ISP_HDR_CHAN_MAX],
					 float max_exposure[RTS_ISP_HDR_CHAN_MAX])
{
	struct gc4103_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;


	status = &g_status[isp_id];

	if (status->hdr == LINEAR_MODE) {
		min_exposure[0] = status->exp_step;
		max_exposure[0] = vts * status->exp_step;
		
		debug("expusre_min = %1.f , expusre_max = %1.f\n", min_exposure[0],max_exposure[0]);
	} 
	else {
		uint32_t tmp1;
		uint32_t tmp2;
		uint16_t max_long_exp = vts - AE_MAX_SHORT_EXP_BASE;
		float define_sensor_short_exp_min;
	
		// Sensor exposure formula
		// short exposure <= vb ,vb = frame_length(VTS) - window_height(sensor actually output = 1456) - 20 - 16
		// long exposure + short exposure<= framelength => long exposure <= framelength - short exposure
		// short expousre line(time) = interval between long and short exposure frame.
		tmp1 = AE_MAX_SHORT_EXP_BASE;
		tmp2 = (uint32_t)(max_long_exp / (ratio[0] + 1));
		tmp1 = tmp1 < tmp2 ? tmp1 : tmp2;

/*	
		if (status->fusion_mode)
			define_sensor_short_exp_min = SENSOR_MIN_EXP_LINE_VHDR_OFF;
		else
			define_sensor_short_exp_min = SENSOR_MIN_EXP_LINE;
*/	
		define_sensor_short_exp_min = SENSOR_MIN_EXP_LINE;
		max_exposure[1] = tmp1 * status->exp_step;
		min_exposure[1] = define_sensor_short_exp_min * status->exp_step;
		max_exposure[0] = max_exposure[1] * ratio[0];
		min_exposure[0] = min_exposure[1] * ratio[0];

	
		debug("long_max_exposure_=%f, long_min_exposure=%f\n", max_exposure[0], min_exposure[0]);
		debug("short_max_exposure_=%f, short_min_exposure=%f\n", max_exposure[1], min_exposure[1]);
	}

	return RTS_ISP_OK;
}

static uint16_t get_sensor_gain_reg_linear(float fgain, struct gc4103_status *status)
{
	int i;
	uint16_t gain = fgain * 64;
	if (gain >= (uint16_t)((float)ANALOG_GAIN_MAX_RATIO * 64.f)) {
		gain = (uint16_t)((float)ANALOG_GAIN_MAX_RATIO * 64.f);
		status->gain_reg_num = (uint8_t)(ARRAY_SIZE(g_gc4103_gain_config_linear) - 1);
	} 
	else {
		for (i = 0; i < ARRAY_SIZE(g_gc4103_gain_config_linear) - 1; i++) {
			if (gain >= g_gc4103_gain_config_linear[i].linear_gain_value &&
			    gain < g_gc4103_gain_config_linear[i + 1].linear_gain_value) {
				gain = g_gc4103_gain_config_linear[i].linear_gain_value;
				status->gain_reg_num = i;
				break;
			}
		}
	}
	return gain;
}
static uint16_t get_sensor_gain_reg_hdr(float fgain, struct gc4103_status *status)
{
	int i;
	uint16_t gain = fgain * 64;
	if (gain >= (uint16_t)((float)ANALOG_GAIN_MAX_RATIO * 64.f)) {
		gain = (uint16_t)((float)ANALOG_GAIN_MAX_RATIO * 64.f);
		status->gain_reg_num = (uint8_t)(ARRAY_SIZE(g_gc4103_gain_config_hdr) - 1);
	} 
	else {
		for (i = 0; i < ARRAY_SIZE(g_gc4103_gain_config_hdr) - 1; i++) {
			if (gain >= g_gc4103_gain_config_hdr[i].hdr_gain_value &&
			    gain < g_gc4103_gain_config_hdr[i + 1].hdr_gain_value) {
				gain = g_gc4103_gain_config_hdr[i].hdr_gain_value;
				status->gain_reg_num = i;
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

static int gc4103_get_tuned_again(uint32_t isp_id,
				  float again[RTS_ISP_HDR_CHAN_MAX])
{
	int gain_reg;
	struct gc4103_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !again)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	if (status->hdr == LINEAR_MODE) {
		gain_reg = get_sensor_gain_reg_linear(again[0], status);
		again[0] = get_sensor_real_gain(gain_reg);
	}
	else {
		gain_reg = get_sensor_gain_reg_hdr(again[0], status);
		again[0] = get_sensor_real_gain(gain_reg);
		gain_reg = get_sensor_gain_reg_hdr(again[1], status);
		again[1] = get_sensor_real_gain(gain_reg);
	}	

	return RTS_ISP_OK;
}

static int gc4103_get_tuned_dgain(uint32_t isp_id,
				  float dgain[RTS_ISP_HDR_CHAN_MAX])
{
	struct gc4103_status *status;
	
	if (isp_id >= SUPPORTED_ISP_NUM || !dgain)
		return -RTS_ISP_EINVAL;
	
	status = &g_status[isp_id];
	
	dgain[0] = 1.0f;
	
	if (status->hdr == HDR_MODE)
		dgain[1] = 1.0f;

	return RTS_ISP_OK;
}

static int gc4103_get_exposure_gain_info(uint32_t isp_id,
					 const struct rts_isp_sensor_exp_gain *exp_gain,
					 struct rts_isp_sync_regs *regs)
{
	int i;
	struct gc4103_status *status;
	struct rts_isp_sync_reg *reg;

	uint16_t vts;
	uint16_t exp_lines[2];
	
	
	if (isp_id >= SUPPORTED_ISP_NUM || !exp_gain || !regs)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	vts = exp_gain->vts;
	reg = regs->reg;

	if (status->hdr == LINEAR_MODE) {

		i = 0;
		
		/* set vts */
		if (abs(status->last_vts - vts) > 0.001f) {
			set_sync_i2c(&reg[i++], 0x0340, vts >> 8);
			set_sync_i2c(&reg[i++], 0x0341, vts & 0xff);
			status->last_vts = vts;
		}		
		
		/* set exposure */
		if (abs(status->last_exposure[0] - exp_gain->exposure[0]) > 0.001f) {
			exp_lines[0] = exp_gain->exposure[0] / status->exp_step + 0.5f;
			set_sync_i2c(&reg[i++], 0x0202, exp_lines[0] >> 8);
			set_sync_i2c(&reg[i++], 0x0203, exp_lines[0] & 0xff);
			status->last_exposure[0] = exp_gain->exposure[0];
		}

		/* set gain */
		if (abs(status->last_gain_reg_num - status->gain_reg_num) > 0.001f) {		
			set_sync_i2c(&reg[i++], 0x0914,
						g_gc4103_gain_config_linear[status->gain_reg_num].linear_reg_0914);
			set_sync_i2c(&reg[i++], 0x0915,
						g_gc4103_gain_config_linear[status->gain_reg_num].linear_reg_0915);
			set_sync_i2c(&reg[i++], 0x0225,
						g_gc4103_gain_config_linear[status->gain_reg_num].linear_reg_0225);
			set_sync_i2c(&reg[i++], 0x0e67,
						g_gc4103_gain_config_linear[status->gain_reg_num].linear_reg_0e67);
			set_sync_i2c(&reg[i++], 0x0e68,
						g_gc4103_gain_config_linear[status->gain_reg_num].linear_reg_0e68);
			set_sync_i2c(&reg[i++], 0x0242,
						g_gc4103_gain_config_linear[status->gain_reg_num].linear_reg_0242);

			status->last_gain_reg_num = status->gain_reg_num;
		}
	}
	else{
		i = 0;

		#if 1
		debug("INFO EXP=%f, %f, gain=%d, VTS=%d\n", exp_gain->exposure[0],exp_gain->exposure[1],status->gain_reg_num,exp_gain->vts);

		for (i = 0; i < 2; i++) {
			exp_lines[i] = (exp_gain->exposure[i] / status->exp_step + 0.5f);
		}
		i = 0;
		/* set vts */
		if (abs(status->last_vts - vts) > 0.001f) {
			set_sync_i2c(&reg[i++], 0x0340, vts >> 8);
			set_sync_i2c(&reg[i++], 0x0341, vts & 0xff);

			status->last_vts = vts;
		}

		/* set exposure */
		if (abs(status->last_exposure[1] - exp_gain->exposure[1]) > 0.001f) {
			set_sync_i2c(&reg[i++], 0x0200, exp_lines[1] >> 8);
			set_sync_i2c(&reg[i++], 0x0201, exp_lines[1] & 0xff);

			status->last_exposure[1] = exp_gain->exposure[1];
		}

		if (abs(status->last_exposure[0] - exp_gain->exposure[0]) > 0.001f) {
			set_sync_i2c(&reg[i++], 0x0202, exp_lines[0] >> 8);
			set_sync_i2c(&reg[i++], 0x0203, exp_lines[0] & 0xff);

			status->last_exposure[0] = exp_gain->exposure[0];
		}

		/* set gain */
		if (abs(status->last_gain_reg_num - status->gain_reg_num) > 0.001f) {		
			set_sync_i2c(&reg[i++], 0x0914,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0914);
			set_sync_i2c(&reg[i++], 0x0915,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0915);
			set_sync_i2c(&reg[i++], 0x0916,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0916);
			set_sync_i2c(&reg[i++], 0x0917,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0917);
			set_sync_i2c(&reg[i++], 0x0225,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0225);
			set_sync_i2c(&reg[i++], 0x0e68,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0e68);
			set_sync_i2c(&reg[i++], 0x0e67,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0e67);
			set_sync_i2c(&reg[i++], 0x0242,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0242);
			set_sync_i2c(&reg[i++], 0x031d,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_031d);
			set_sync_i2c(&reg[i++], 0x0e28,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_0e28);
			set_sync_i2c(&reg[i++], 0x031d,
						g_gc4103_gain_config_hdr[status->gain_reg_num].hdr_reg_031d_2);		
			status->last_gain_reg_num = status->gain_reg_num;
		}
		#endif
	}
	regs->num = i;

	return RTS_ISP_OK;
}

static int gc4103_set_mirror_flip(uint32_t isp_id,
								  struct rts_isp_sensor_mirror_flip *mf_info)
{
	int i;
	uint16_t bySnrImgDir;
	struct rts_isp_sync_reg *reg;
	struct gc4103_status *status;

	bySnrImgDir = mf_info->mirror_en != 0;
	bySnrImgDir = (mf_info->flip_en != 0) << 1 | bySnrImgDir;
	mf_info->delay_frames = 1;

	i = 0;
	reg = mf_info->regs.reg;
	switch(bySnrImgDir)//
	{
		case 0: //normal
		default:
			set_sync_i2c(&reg[i++], 0x0a73, 0xe0);
			set_sync_i2c(&reg[i++], 0x022c, 0x00);
			set_sync_i2c(&reg[i++], 0x0063, 0x00);
			set_sync_i2c(&reg[i++], 0x0722, 0x00);
		break;
		case 1: 	// Mirror
			set_sync_i2c(&reg[i++], 0x0a73, 0xe1);
			set_sync_i2c(&reg[i++], 0x022c, 0x01);
			set_sync_i2c(&reg[i++], 0x0063, 0x01);
			set_sync_i2c(&reg[i++], 0x0722, 0x02);
		break;
		case 2: 		// VFlip
			set_sync_i2c(&reg[i++], 0x0a73, 0xe2);
			set_sync_i2c(&reg[i++], 0x022c, 0x02);
			set_sync_i2c(&reg[i++], 0x0063, 0x02);
			set_sync_i2c(&reg[i++], 0x0722, 0x00);
		break;
		case 3: 	// Rotate
			set_sync_i2c(&reg[i++], 0x0a73, 0xe3);
			set_sync_i2c(&reg[i++], 0x022c, 0x03);
			set_sync_i2c(&reg[i++], 0x0063, 0x03);
			set_sync_i2c(&reg[i++], 0x0722, 0x02);
		break;
	}
	mf_info->regs.num = i;
	return RTS_ISP_OK;
}

static int gc4103_check(uint32_t isp_id)
{
	int ret;
	int id;
	struct rts_isp_i2c_reg reg;

	reg.addr = 0x03f0;
	ret = rts_isp_read_sensor_reg(isp_id, &reg);
	if (ret)
		return ret;
	id = reg.data << 8;

	reg.addr = 0x03f1;
	ret = rts_isp_read_sensor_reg(isp_id, &reg);
	if (ret)
		return ret;
	id |= reg.data;
	
	printf("sensor id=%x\r\n",id);
	
	if (id == 0x4103)
		return RTS_ISP_OK;
	else
		return -RTS_ISP_EINVAL;
}

static const struct rts_isp_sensor_ops gc4103_ops = {
	.ops_version = SENSOR_OPS_VERSION,
	.name = "gc4103",
	.get_info = gc4103_get_info,
	.get_init_info = gc4103_get_init_info,
	.start = gc4103_start,
	.get_exposure_range = gc4103_get_exposure_range,
	.get_tuned_again = gc4103_get_tuned_again,
	.get_tuned_dgain = gc4103_get_tuned_dgain,
	.get_exposure_gain_info = gc4103_get_exposure_gain_info,
	.set_mirror_flip = gc4103_set_mirror_flip,
	.check = gc4103_check,

};


const struct rts_isp_sensor_ops *rts_isp_get_sensor_ops(void)
{
	return &gc4103_ops;
}

