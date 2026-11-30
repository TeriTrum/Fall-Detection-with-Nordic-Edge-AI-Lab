#include <zephyr/sys/printk.h>
#include <zephyr/kernel.h>
#include <zephyr/debug/thread_analyzer.h>

#include "amrwb_nrf.h"
#include "dec_if.h"

/*
 * Bang kich thuoc frame (byte, BAO GOM header) cho AMR-WB, tinh tu
 * bitrate chuan cua tung mode:
 *
 * mode : kbit/s : bit/frame(20ms) : ceil(b/f/8) payload : +1 header = TONG
 *   0  :  6.60  :  132            : 17                  : 18
 *   1  :  8.85  :  177            : 23                  : 24
 *   2  : 12.65  :  253            : 32                  : 33
 *   3  : 14.25  :  285            : 36                  : 37
 *   4  : 15.85  :  317            : 40                  : 41
 *   5  : 18.25  :  365            : 46                  : 47
 *   6  : 19.85  :  397            : 50                  : 51
 *   7  : 23.05  :  461            : 58                  : 59
 *   8  : 23.85  :  477            : 60                  : 61
 *   9  : SID    :  40             : 5                   : 6    Silence Insertion Descriptor
 *  10-13: du phong (tuong lai)    :                     : 0
 *  14  : SPEECH_LOST              :                     : 1 (dac biet)
 *  15  : NO_DATA                  :                     : 1 (dac biet)
 */
static const int amr_wb_frame_size_table[16] = {
    18, 24, 33, 37, 41, 47, 51, 59, 61, 6, 0, 0, 0, 0, 1, 1
};

// Con tro void de luu trang thai cua 3 ham D_IF
static void *s_wb_dec_state = NULL;

// Ham khoi tao
int amr_wb_decoder_init(void)
{
    s_wb_dec_state = D_IF_init();
    return s_wb_dec_state ? 0 : -1;
}

// Ham giai phong bo nho
void amr_wb_decoder_deinit(void)
{
    if (s_wb_dec_state) {
        D_IF_exit(s_wb_dec_state);
        s_wb_dec_state = NULL;
    }
}

// Ham giai nen 1 frame 320 sample PCM
int amr_wb_decode_frame(const uint8_t *packet, int packet_size,
                         int16_t pcm_out[AMR_WB_FRAME_SAMPLES])
{
    D_IF_decode(s_wb_dec_state, packet, pcm_out, 0);
    return 0;
}

// Ham tra ve frame da giai nen thanh cong
int amr_wb_decode_bitstream(const uint8_t *bitstream, size_t bitstream_size,
                             amr_wb_frame_callback_t on_frame)
{
    size_t offset = 0;
    int16_t frame_count = 0;

    // Vong lap giai nen tung frame, goi callback on_frame cho moi frame
    while (offset < bitstream_size) {

        // Lay byte header
        uint8_t first_byte = bitstream[offset];

        // Lay so mode
        int mode = (first_byte >> 3) & 0x0F;

        // Lay so byte trong 1 frame
        int frame_bytes = amr_wb_frame_size_table[mode];

        // DEBUG: In thong tin frame dang giai nen
        // printk("[FRAME %d] offset=%u first_byte=0x%02X mode=%d frame_bytes=%d\n", frame_count, (unsigned int)offset, first_byte, mode, frame_bytes);

        /* Kiem tra dieu kien loi trong frame
         * frame_bytes <= 0: mode khong hop le (10 - 13)
         * offset + (size_t)frame_bytes > bitstream_size: offset + frame_bytes vuot qua so byte trong mang encode
         */
        if (frame_bytes <= 0 || offset + (size_t)frame_bytes > bitstream_size) {
            printk("frame hien tai loi hoac khong hop le\n");
            break;
        }

        // Frame da decode se luu vao mang nay
        static int16_t pcm_frame[AMR_WB_FRAME_SAMPLES];

        // Quan trong: Giai nen 1 frame
        amr_wb_decode_frame(&bitstream[offset], frame_bytes, pcm_frame);
        
        // Goi callback on_frame de truyen PCM ra loa
        on_frame(pcm_frame, AMR_WB_FRAME_SAMPLES);

        // Tang offset tuong ung voi so byte da decode trong frame
        offset += (size_t)frame_bytes;

        // tang so frame
        frame_count++;
    }
    return frame_count;
}