#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <stdio.h>
#include <string.h>

#include "bmi270_init.h"

LOG_MODULE_REGISTER(BMI270_INIT, LOG_LEVEL_INF);

#define BMI270_NODE DT_NODELABEL(bmi270) // I2C addr: 0x68
static const struct i2c_dt_spec bmi270_i2c = I2C_DT_SPEC_GET(BMI270_NODE);

// Khoi tao bien toan cuc cho BMI270
struct bmi2_dev bmi270_dev;

// Sensor power on
static void hardware_early_init(void)
{
	const struct device *gpio3_dev = DEVICE_DT_GET(DT_NODELABEL(gpio3));
	if (device_is_ready(gpio3_dev)) {
		gpio_pin_configure(gpio3_dev, 11, GPIO_OUTPUT | GPIO_OUTPUT_INIT_HIGH);
	}
}

// Ham doc I2C theo chuan API cua BOSCH
static int8_t bmi2_i2c_read(uint8_t reg_addr, uint8_t *reg_data, uint32_t len, void *intf_ptr)
{
	static uint8_t safe_rx_buf[256] __attribute__((aligned(4)));
	if (len > sizeof(safe_rx_buf)) {
		return -2;
	}

	int err =
		i2c_burst_read_dt((const struct i2c_dt_spec *)intf_ptr, reg_addr, safe_rx_buf, len);
	if (err == 0) {
		memcpy(reg_data, safe_rx_buf, len);
		return 0;
	}
	return -2;
}

// Ham ghi I2C theo chuan API cua BOSCH
static int8_t bmi2_i2c_write(uint8_t reg_addr, const uint8_t *reg_data, uint32_t len,
			     void *intf_ptr)
{
	uint8_t tx_buf[256];
	if (len >= sizeof(tx_buf)) {
		return -2;
	}

	tx_buf[0] = reg_addr;
	memcpy(&tx_buf[1], reg_data, len);

	int err = i2c_write_dt((const struct i2c_dt_spec *)intf_ptr, tx_buf, len + 1);
	return err ? -2 : 0;
}

static void bmi2_delay_us(uint32_t period, void *intf_ptr)
{
	k_busy_wait(period);
}

// Ham khoi tao tat ca
int8_t bmi270_config(void)
{
	int8_t rslt; // Bien kiem tra ket qua tra ve theo API cua BOSCH

	hardware_early_init();

	// Kiem tra I2C
	if (!i2c_is_ready_dt(&bmi270_i2c)) {
		LOG_ERR("Bus I2C hoac thiet bi chua san sang!\n");
		return -1;
	}

	// Map thu vien Bosch vao I2C
	bmi270_dev.intf = BMI2_I2C_INTF; // Chi dung I2C
	bmi270_dev.intf_ptr = (void *)&bmi270_i2c;
	bmi270_dev.read = bmi2_i2c_read; // 2 ham giao tiep voi phan cung
	bmi270_dev.write = bmi2_i2c_write;
	bmi270_dev.delay_us = bmi2_delay_us; // doi 2ms (Power on time)
	bmi270_dev.read_write_len = 64;      // Moi lan doc toi da 64 bytes
	bmi270_dev.config_file_ptr = NULL;

	// Khoi tao BMI270
	rslt = bmi270_context_init(&bmi270_dev);
	if (rslt != BMI2_OK) {
		LOG_ERR("\nBMI270 Device ID Mismatch, Error: %d\n", rslt);
		return rslt;
	}

	else {
		LOG_INF("Device ID OK: 0x%02X\n", BMI270_CONTEXT_CHIP_ID);
	}

	// Tat che do tiet kiem dien cua sensor
	bmi2_set_adv_power_save(BMI2_DISABLE, &bmi270_dev);

	// Cau hinh BMI270
	struct bmi2_sens_config config[2] = {0};

	// ACCE config
	config[0].type = BMI2_ACCEL;
	bmi2_get_sensor_config(&config[0], 1, &bmi270_dev);
	config[0].cfg.acc.odr = BMI2_ACC_ODR_200HZ;         // Tan so lay mau 200Hz
	config[0].cfg.acc.range = BMI2_ACC_RANGE_8G;        // Thang do 8g
	config[0].cfg.acc.bwp = BMI2_ACC_NORMAL_AVG4;       // Lay trung binh 4 mau de lam min data
	config[0].cfg.acc.filter_perf = BMI2_PERF_OPT_MODE; // Toi uu hieu suat

	// GYRO config
	config[1].type = BMI2_GYRO;
	bmi2_get_sensor_config(&config[1], 1, &bmi270_dev);
	config[1].cfg.gyr.odr = BMI2_GYR_ODR_200HZ;         // Tan so lay mau 200Hz
	config[1].cfg.gyr.range = BMI2_GYR_RANGE_2000;      // Thang do 2000 dps (degree per sec)
	config[1].cfg.gyr.bwp = BMI2_GYR_NORMAL_MODE;       // Che do loc binh thuong
	config[1].cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE; // Toi uu hieu suat
	config[1].cfg.gyr.noise_perf = BMI2_PERF_OPT_MODE;  // Toi uu chong nhieu

	// set sensor config and check
	rslt = bmi2_set_sensor_config(config, 2, &bmi270_dev);
	if (rslt != BMI2_OK) {
		LOG_ERR("bmi2_set_sensor_config fail: %d\n", rslt);
		return rslt;
	}

	uint8_t sens_list[2] = {BMI2_ACCEL, BMI2_GYRO};

	// Enable ACCEL and GYRO
	rslt = bmi270_context_sensor_enable(sens_list, 2, &bmi270_dev);
	if (rslt != BMI2_OK) {
		LOG_ERR("\nLoi bat tinh nang cam bien. Ma loi: %d\n", rslt);
		return rslt;
	}
	return 0;
}

int bmi270_read_raw_data(float out[6])
{
	struct bmi2_sens_data bmi2_data;
	memset(&bmi2_data, 0, sizeof(struct bmi2_sens_data));

	// Bien chua trang thai cua bmi270
	uint8_t bmi_status = 0;

	// Doc thanh ghi trang thai
	int rslt = bmi2_get_status(&bmi_status, &bmi270_dev);

	if ((rslt == BMI2_OK) && (bmi_status & BMI2_DRDY_ACC) && (bmi_status & BMI2_DRDY_GYR)) {
		// Lay du lieu tho cua cam bien
		if (bmi2_get_sensor_data(&bmi2_data, &bmi270_dev) == BMI2_OK) {

			// Lay du lieu gia toc va doi ve don vi mg
			out[0] = (bmi2_data.acc.x) / 4.096f;
			out[1] = (bmi2_data.acc.y) / 4.096f;
			out[2] = (bmi2_data.acc.z) / 4.096f;

			// Lay du lieu goc quay va doi ve don vi dps
			out[3] = (bmi2_data.gyr.x) / 16.384f;
			out[4] = (bmi2_data.gyr.y) / 16.384f;
			out[5] = (bmi2_data.gyr.z) / 16.384f;
		}
	}
	return 0;
}
