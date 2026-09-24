/*
 * Realtek Semiconductor Corp.
 *
 * OV12890 12M / 8M resolution switch header
 *
 * OV12890_RES_SEL selects the output resolution:
 *   OV12890_RES_12M -> 4032x3024 (12M, full)
 *   OV12890_RES_8M  -> 3264x2448 (8M, crop)
 *
 * This macro is shared by sensor_ov12890_mipi_full.c (sensor output)
 * and sensor_ov12890_mipi_seq.c (ISP sequential-stripe processing tile).
 */

#ifndef _SENSOR_OV12890_RES_H_
#define _SENSOR_OV12890_RES_H_

#define OV12890_RES_12M 0
#define OV12890_RES_8M  1

/* 0 = 12M (4032x3024), 1 = 8M (3264x2448) */
#define OV12890_RES_SEL  OV12890_RES_8M

#endif /* _SENSOR_OV12890_RES_H_ */
