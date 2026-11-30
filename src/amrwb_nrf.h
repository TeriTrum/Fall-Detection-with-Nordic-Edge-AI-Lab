#ifndef AMR_EMBEDDED_H
#define AMR_EMBEDDED_H

#include <stdint.h>
#include <stddef.h>

#define AMR_WB_FRAME_SAMPLES   320   // 20ms @ 16kHz
#define AMR_WB_MAX_PACKET_SIZE 64    // du cho frame lon nhat (mode 8)

int amr_wb_decoder_init(void);
void amr_wb_decoder_deinit(void);

int amr_wb_decode_frame(const uint8_t *packet, int packet_size,
                         int16_t pcm_out[AMR_WB_FRAME_SAMPLES]);

typedef void (*amr_wb_frame_callback_t)(const int16_t *pcm, size_t num_samples);

int amr_wb_decode_bitstream(const uint8_t *bitstream, size_t bitstream_size,
                             amr_wb_frame_callback_t on_frame);

#endif