/*
 * Realtek Semiconductor Corp.
 * Copyright (C) 2017 Grant Shen <grant_shen@realsil.com.cn>
 * Copyright (C) 2019 Sherry Cheng <sherry_cheng@realsil.com.cn>
 */


#include <stdio.h>
#include <sensor_entry.h>
#include "rts_isp_sensor_lib.h"

#define SNR_MODE 0	//0=3M,1=12M,2=108M
#if(SNR_MODE == 1)
	#include "hm6s_init_registers_12m.h"
#elif(SNR_MODE == 2)
	#include "hm6s_init_registers_108m.h"
#else
	#include "hm6s_init_registers.h"
#endif
#define AE_WORKAROUND	0	/* 0 = use default setting, 1 = work around setting */

#define SUPPORTED_ISP_NUM 1
#define RTS_ISP_HDR_CHAN_MAX 2
#define ARRAY_SIZE(array) (sizeof(array) / sizeof(array[0]))
#define abs(x) ((x) >= 0 ? (x) : -(x))

struct fps_info {
	float fps;
	uint32_t hts;
	uint32_t clk;
};

struct hm6s_status {
	enum rts_isp_sensor_hdr_mode hdr;
	int min_vts;
	float exp_step;
	float last_exposure;
	int num;
	struct rts_isp_i2c_reg regs1[3];
};

struct hm6s_gain_config {
	uint16_t gain_value;
	uint16_t reg_value;
};

static struct hm6s_status g_status[SUPPORTED_ISP_NUM] = {[0].hdr = LINEAR_MODE};

//TODO: Verify Data
static const struct fps_info g_hm6s_fps_info_asic[] = {
#if(SNR_MODE == 0)
	{30.0f, 2217, 164000000}, //VTS 1612
#else
	{30.0f, 4278, 164000000}, //VTS 1612
#endif
};

static struct hm6s_gain_config hm6s_Again_config[] = {
/*   Sensor gain coefficient										*/
/*   (DEC) (DEC) 													*/
/*	 gain_value 1, reg_value(Max = 16x)			*/
#if (!AE_WORKAROUND)
	{	16,	0x0020},	//1x
	{	32,	0x0040},	//2x
	{	48,	0x0060},	//3x
	{  128, 0x0100},	//8x
	{  160, 0x0140},	//10x
	{  192, 0x0180},	//12x
	{  256, 0x0200},	//16x
#else
	{  16, 0x0100},	//8x
	{  20, 0x0140},	//10x
	{  24, 0x0180},	//12x
	{  32, 0x0200},	//16x
#endif
};

static int hm6s_get_info(uint32_t isp_id, struct rts_isp_sensor_info *info)
{
	int i;
	struct rts_isp_snr_pwr *up = &info->power_up;
	struct rts_isp_snr_pwr *down = &info->power_down;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	info->modes.mode[0].fps = g_hm6s_fps_info_asic[0].fps;
	info->modes.mode[0].hdr = LINEAR_MODE;
	info->modes.mode[0].size.w = 2000;
	info->modes.mode[0].size.h = 1500;
	info->modes.num = 1;

	info->i2c.i2c_id = 0x10;

	info->i2c.addr_len = 2;
	info->i2c.data_len = 2;

	info->cur_hdr_mode = g_status->hdr;

	i = 0;
	//Disable everything
	//set_power_item(&up->items[i++], SNR_PWRCTRL_GPIO, GPIO_LOW, 0);
	//set_power_item(&up->items[i++], SNR_HCLK, 0, 0);
	//set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_LOW, 0);
	//set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 10000);
	//Enable sequence:
	//Enable power ctrl
	//set_power_item(&up->items[i++], SNR_PWRCTRL_GPIO, GPIO_HIGH, 100000);
	//Enable reset Pins
	set_power_item(&up->items[i++], SNR_RST_GPIO, GPIO_HIGH, 0);
	set_power_item(&up->items[i++], SNR_PWDN_GPIO, GPIO_HIGH, 5000);
	//Enable sys clock
	set_power_item(&up->items[i++], SNR_HCLK, CLK_24M, 50000);



	up->num = i;
	i = 0;
	set_power_item(&down->items[i++], SNR_RST_GPIO, GPIO_LOW, 10000);
	set_power_item(&down->items[i++], SNR_PWDN_GPIO, GPIO_LOW, 100000);
	set_power_item(&down->items[i++], SNR_HCLK, 0, 10000);
	set_power_item(&down->items[i++], SNR_PWRCTRL_GPIO, GPIO_LOW, 100000);
	down->num = i;

	return RTS_ISP_OK;
}

static const struct fps_info *hm6s_get_fps_info(uint16_t fps)
{
	int i;

		for (i = 0; i < ARRAY_SIZE(g_hm6s_fps_info_asic); i++)
			if (fps == g_hm6s_fps_info_asic[i].fps)
				break;
		if (i == ARRAY_SIZE(g_hm6s_fps_info_asic))
			return NULL;
		return &g_hm6s_fps_info_asic[i];

}

static int hm6s_get_init_info(uint32_t isp_id,
				const struct rts_isp_sensor_mode *mode,
				struct rts_isp_sensor_init_info *info)
{
	const struct fps_info *fps_info;
	struct hm6s_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !info)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	status->hdr = mode->hdr;

	fps_info = hm6s_get_fps_info(mode->fps);
	if (!fps_info)
		return -RTS_ISP_EINVAL;
		

	set_init_i2c_regs(info->sensor_regs[0], g_hm6s_i2c_init_regs_asic, 0);

	info->interface.interface = SNR_INTERFACE_MIPI;
	info->interface.mipi.lanes = MIPI_LANE0 | MIPI_LANE1;
	info->interface.mipi.hs_term = 0x5;
	info->interface.type = RAW_SENSOR;
	info->interface.bit_depth = SNR_10BIT;
	info->mipi_behavor = NONE_HDR;

	info->size.w = 2000;
	info->size.h = 1500;
	info->start.x = 0;
	info->start.y = 0;

	info->hts = fps_info->hts;
	info->pclk = fps_info->clk;
#if(SNR_MODE == 0)
	info->min_vts = status->min_vts = 2465;
#else
	info->min_vts = status->min_vts = 1277;
#endif
	//info->min_vts = status->min_vts = 1640;
	info->max_vts = 65535 - info->min_vts;

	status->exp_step = 1e6 * info->hts / info->pclk; /* us */
	//info->exposure_step = status->exp_step;

	return RTS_ISP_OK;
}

static int hm6s_start(uint32_t isp_id)
{
	struct hm6s_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	status->last_exposure = 0;

	return RTS_ISP_OK;
}

static uint16_t get_sensor_gain_reg(float fgain, struct hm6s_status *status)
{
	int i;
	uint16_t gain = fgain * 16;
	
	if (gain >= 256) {	//32x
		gain = 256;
		status->num = 6;
	} else {
		for (i = 0; i < ARRAY_SIZE(hm6s_Again_config) - 1; i++) {
			if (gain >= hm6s_Again_config[i].gain_value &&
			    gain < hm6s_Again_config[i + 1].gain_value) {
				gain = hm6s_Again_config[i].gain_value;
				status->num = i;
				break;
			}
		}
	}
	return gain;
}

static float get_sensor_real_gain(uint16_t reg_value)
{
	return reg_value / 16.0f;
}

uint16_t clip_d_word(uint16_t current, uint16_t minimum, uint16_t maximum)
{
	if (current > maximum)
		return maximum;
	if (current < minimum)
		return minimum;
	return current;
}

static int hm6s_get_tuned_again(uint32_t isp_id,
				  float again[RTS_ISP_HDR_CHAN_MAX])
{
	int gain_reg;
	struct hm6s_status *status;

	if (isp_id >= SUPPORTED_ISP_NUM || !again)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];

	gain_reg = get_sensor_gain_reg(again[0], status);
	again[0] = get_sensor_real_gain(gain_reg);

	return RTS_ISP_OK;
}

static int hm6s_get_tuned_dgain(uint32_t isp_id,
				  float dgain[RTS_ISP_HDR_CHAN_MAX])
{
	if (isp_id >= SUPPORTED_ISP_NUM || !dgain)
		return -RTS_ISP_EINVAL;

	dgain[0] = 1.0f;

	return RTS_ISP_OK;
}

static int hm6s_get_exposure_gain_info(uint32_t isp_id,
					 const struct rts_isp_sensor_exp_gain *exp_gain,
					 struct rts_isp_sync_regs *regs)
{
	int i;
	uint32_t vts;
	struct hm6s_status *status;
	struct rts_isp_sync_reg *reg;
	uint16_t exposure_rows;

	if (isp_id >= SUPPORTED_ISP_NUM || !exp_gain || !regs)
		return -RTS_ISP_EINVAL;

	status = &g_status[isp_id];
	vts = exp_gain->vts;
	reg = regs->reg;

	//if(vts < 1640)
	//	vts = 1640;

	i = 0;
	if (abs(status->last_exposure - exp_gain->exposure[0]) > 0.001f) {
	 	exposure_rows = exp_gain->exposure[0] / status->exp_step + 0.5f;
	 	set_sync_i2c(&reg[i++], 0x0202, exposure_rows);
	 	status->last_exposure = exp_gain->exposure[0];
	}

	set_sync_i2c(&reg[i++], 0x0204, hm6s_Again_config[status->num].reg_value);
	//set_sync_i2c(&reg[i++], 0x3509, status->num & 0xff);
	//set_sync_i2c(&reg[i++], 0x380E, vts >> 8);
	//set_sync_i2c(&reg[i++], 0x380F, vts & 0xff);
	regs->num = i;
	
	return RTS_ISP_OK;
}

static int hm6s_check(uint32_t isp_id)
{
	int ret;
	int id;
	struct rts_isp_i2c_reg reg;

	//TODO check sensor ID
	//rts_isp_sensor_access_prepare();
	reg.addr = 0x0000; //chip ID high byte
	ret = rts_isp_read_sensor_reg(isp_id, &reg);
	if (ret < 0) {
		//rts_isp_sensor_access_unprepare();
		printf("[DRIVER] hm6s_check read sensor ID failed: %d\r\n", ret);
		return -RTS_ISP_EINVAL;
	}
	
	//rts_isp_sensor_access_unprepare();

	id = reg.data;

#if(SNR_MODE == 1)
	printf("[DRIVER] HM6S Compile time %s %s, Sensor ID = 0x%X, mode=12M\r\n", __DATE__, __TIME__, id);
#elif(SNR_MODE == 2)
	printf("[DRIVER] HM6S Compile time %s %s, Sensor ID = 0x%X, mode=108M\r\n", __DATE__, __TIME__, id);
#else
	printf("[DRIVER] HM6S Compile time %s %s, Sensor ID = 0x%X, mode=3M\r\n", __DATE__, __TIME__, id);
#endif
	
	if (1 /*id == 0x1AD6*/){
		return RTS_ISP_OK;
	}
	else {
		return -RTS_ISP_EINVAL;
	}
}

static const struct rts_isp_sensor_ops hm6s_ops = {
	.ops_version = SENSOR_OPS_VERSION,
	.name = "hm6s",

	.get_info = hm6s_get_info,
	.get_init_info = hm6s_get_init_info,
	.start = hm6s_start,
	.get_tuned_again = hm6s_get_tuned_again,
	.get_tuned_dgain = hm6s_get_tuned_dgain,
	.get_exposure_gain_info = hm6s_get_exposure_gain_info,
	//.set_mirror_flip = hm6s_set_mirror_flip,
	.check = hm6s_check,

};


const struct rts_isp_sensor_ops *rts_isp_get_sensor_ops(void)
{
	return &hm6s_ops;
}


