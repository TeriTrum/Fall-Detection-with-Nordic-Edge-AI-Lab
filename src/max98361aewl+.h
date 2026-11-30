#ifndef AUDIO_OUTPUT_H
#define AUDIO_OUTPUT_H

#include <stdint.h>
#include <stddef.h>

/* Khoi tao I2S, cau hinh dung thong so cho MAX98361A.
 * Goi 1 lan duy nhat luc startup (truoc khi dung cac ham khac).
 * Tra ve 0 neu thanh cong, <0 neu loi. */
int audio_output_init(void);

/* Bao hieu bat dau 1 phien phat (goi truoc vong lap ghi frame).
 * Tra ve 0 neu thanh cong. */
int audio_output_start(void);

/* Ghi 1 frame PCM MONO ra I2S (tu dong nhan doi thanh stereo L=R
 * ben trong, khong can nguoi goi tu lo). Ham nay CO THE BLOCK mot
 * chut neu buffer I2S dang day (cho slab co cho trong).
 * Tra ve 0 neu thanh cong, <0 neu loi. */
int audio_output_write_frame(const int16_t *mono_samples, size_t num_samples);

/* Bao hieu ket thuc phien phat - doi phat het du lieu con trong
 * buffer (drain) roi dung. Goi sau khi ghi frame cuoi cung. */
int audio_output_stop(void);

// Bat nguon cho loa
void speaker_power_on(void);

// Ham phat am thanh
void decode_work_handler();

#endif /* AUDIO_OUTPUT_H */