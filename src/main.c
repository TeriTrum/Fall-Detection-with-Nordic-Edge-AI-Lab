/*
 * Fall detection - BMI270 + Nordic Edge AI (ban toi gian)
 *
 * Chi lam 3 viec: doc cam bien -> dua vao model -> in ket qua cua model.
 * Model: 6 kenh/mau (ax ay az [mg], gx gy gz [dps]), 2 lop.
 */
#include <nrf_edgeai/nrf_edgeai.h>
#include "nrf_ai_generated/nrf_edgeai_user_model.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "bmi270_init.h"

LOG_MODULE_REGISTER(fall_detect, LOG_LEVEL_INF);

#define N_FEATURES 6 /* phai = INPUT_UNIQ_FEATURES_NUM cua model */

/* Thu tu lop: KIEM TRA LAI trong Edge AI Lab */
#define CLASS_NO_FALL 0
#define CLASS_FALL    1

int main(void)
{
	// Model bao nhieu
	nrf_edgeai_t *model = nrf_edgeai_user_model();

	// Khong ton tai model -> return
	if (model == NULL) {
		LOG_ERR("No model");
		return -1;
	}

	// Kiem tra so input (ax, ay, az, gx, gy, gz) va so dau ra (ADL hoac FALL)
	if (nrf_edgeai_uniq_inputs_num(model) != N_FEATURES ||
	    nrf_edgeai_model_outputs_num(model) <= CLASS_FALL) {
		LOG_ERR("Model mismatch: inputs=%u outputs=%u (expected %u inputs, >=2 outputs)",
			(unsigned int)nrf_edgeai_uniq_inputs_num(model),
			(unsigned int)nrf_edgeai_model_outputs_num(model), N_FEATURES);
		return -1;
	}

	// Edge ai init
	nrf_edgeai_err_t err = nrf_edgeai_init(model);

	// Init check
	if (err != NRF_EDGEAI_ERR_SUCCESS) {
		LOG_ERR("EdgeAI init failed: %d", err);
		return -1;
	}

	// Get Edge AI runtime library version
	nrf_edgeai_rt_version_t v = nrf_edgeai_runtime_version();

	LOG_INF("nRF Edge AI runtime %d.%d.%d, window=%u, outputs=%u", v.field.major, v.field.minor,
		v.field.patch, (unsigned int)nrf_edgeai_input_window_size(model),
		(unsigned int)nrf_edgeai_model_outputs_num(model));

	// bmi270 init
	if (bmi270_config() != 0) {
		LOG_ERR("BMI270 init failed");
		return -1;
	}

	float s[N_FEATURES];

	while (1) {
		// Doc rawdata cua bmi270
		if (bmi270_read_raw_data(s) == 0) {

			/* Nap tung mau (rawdata cua bmi270) vao model, SUCCESS nghia la cua so da
			 * day (model se phan tich tung cua so)
			 */
			err = nrf_edgeai_feed_inputs(model, s, N_FEATURES);

			if (err == NRF_EDGEAI_ERR_SUCCESS) {

				// Ham cho rawdata vao model AI phan tich
				err = nrf_edgeai_run_inference(model);

				if (err == NRF_EDGEAI_ERR_SUCCESS) {

					// Tra ve xac suat dau ra cua cac lop (ADL, Fall)
					const flt32_t *p =
						model->decoded_output.classif.probabilities.p_f32;

					// Tra ve lop ma AI quyet dinh (lop co xac suat cao hon)
					uint16_t cls =
						model->decoded_output.classif.predicted_class;

					// Ket qua cua tung cua so
					LOG_INF("class=%u (%s) | no_fall=%d%% fall=%d%%", cls,
						(cls == CLASS_FALL) ? "FALL" : "NO FALL",
						(int)(p[CLASS_NO_FALL] * 100.0f),
						(int)(p[CLASS_FALL] * 100.0f));
				} else {
					LOG_ERR("inference failed: %d", err);
				}
			} else if (err != NRF_EDGEAI_ERR_INPROGRESS) {
				LOG_ERR("feed failed: %d", err);
			}
		}
		k_msleep(1);
	}

	return 0;
}
