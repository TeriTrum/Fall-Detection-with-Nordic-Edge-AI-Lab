#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include <zephyr/logging/log.h>

#include "amrwb_nrf.h"
#include "enc_hex_arr.h"

LOG_MODULE_REGISTER(AUDIO);

#define I2S_NODE DT_NODELABEL(tdm)

#define AUDIO_SAMPLE_RATE_HZ  16000
#define I2S_FRAME_SAMPLES     320   // 1 frame co 320 sample PCM (20ms, 16kHz)
#define I2S_CHANNELS          1     // Mono
#define I2S_WORD_BITS         16
#define I2S_SAMPLE_BYTES      2

#define I2S_BLOCK_SIZE        (I2S_FRAME_SAMPLES * I2S_CHANNELS * I2S_SAMPLE_BYTES)
#define I2S_SLAB_BLOCK_COUNT  5

K_MEM_SLAB_DEFINE(i2s_mem_slab, I2S_BLOCK_SIZE, I2S_SLAB_BLOCK_COUNT, 4);

static const struct device *i2s_dev;
static bool s_stream_started = false;
static int  s_frames_queued_before_start = 0;

#define MIN_BUFFERS_BEFORE_START 1

// Speaker power on P1.05
void speaker_power_on(void)
{
    const struct device *gpio1_dev = DEVICE_DT_GET(DT_NODELABEL(gpio1));
    if (device_is_ready(gpio1_dev))
    {
        gpio_pin_configure(gpio1_dev, 5, GPIO_OUTPUT | GPIO_OUTPUT_INIT_HIGH);
    }
}

// Khoi tao I2S cho max98361aewl+
int audio_output_init(void)
{
    // I2S check
    i2s_dev = DEVICE_DT_GET(I2S_NODE);
    if (!device_is_ready(i2s_dev)) {
        LOG_ERR("Loi: I2S/TDM device chua san sang\n");
        return -1;
    }

    struct i2s_config cfg = {
        .word_size      = I2S_WORD_BITS,                                     // 16 bit
        .channels       = I2S_CHANNELS,                                      // 1 channel: mono
        .format         = I2S_FMT_DATA_FORMAT_I2S,                           // I2S format
        .options        = I2S_OPT_FRAME_CLK_MASTER | I2S_OPT_BIT_CLK_MASTER, // Master mode
        .frame_clk_freq = AUDIO_SAMPLE_RATE_HZ,                              // 16kHz
        .mem_slab       = &i2s_mem_slab,                                     // Memory slab de luu cac block PCM (5 block)
        .block_size     = I2S_BLOCK_SIZE,                                    // Block size = 320 sample * 1 channel * 2 bytes/sample = 640 bytes
        .timeout        = 2000,                                              // 2000ms
    };

    int ret = i2s_configure(i2s_dev, I2S_DIR_TX, &cfg);

    // I2S config check
    if (ret != 0) {
        LOG_ERR("Loi cau hinh I2S: %d\n", ret);
        return ret;
    }

    // DEBUG
    LOG_INF("I2S/TDM san sang: %d Hz, %d kenh, %d-bit "
           "(BCLK = %d x LRCLK)\n",
           cfg.frame_clk_freq, cfg.channels, cfg.word_size,
           cfg.word_size * cfg.channels);
    return 0;
}

// Reset trang thai cua loa, chuan bi phat am thanh
int audio_output_start(void)
{
    // Chua phat am thanh
    s_stream_started = false;

    // Dem so frame da dua vao hang doi, truoc khi I2S chinh thuc chay
    s_frames_queued_before_start = 0;
    return 0;
}

// 
int audio_output_write_frame(const int16_t *mono_samples, size_t num_samples)
{
    // Neu 1 frame PCM hien tai khac 320 -> warning
    if (num_samples != I2S_FRAME_SAMPLES) {
        LOG_WRN("Canh bao: so sample (%u) khac chuan (%d)\n",
               (unsigned int)num_samples, I2S_FRAME_SAMPLES);
    }

    /* Cap phat 1 block tu K_MEM_SLAB_DEFINE (co 5 block)
     * Neu ca 5 block dang ban -> cho 100ms -> sau 100ms neu van khong co block -> return ret
     */
    void *block_ptr;
    int ret = k_mem_slab_alloc(&i2s_mem_slab, &block_ptr, K_MSEC(100));
    if (ret != 0) {
        LOG_ERR("Loi cap phat block (slab het cho): %d\n", ret);
        return ret;
    }

    // Copy du lieu pcm sang block moi cap phat
    for (size_t i = 0; i < num_samples; i++) {
        ((int16_t*)block_ptr)[i] = mono_samples[i];
    }

    // Neu 1 frame khong du 320 sample thi memset cho con thieu toan bo la 0
    if (num_samples < I2S_FRAME_SAMPLES) {
        memset(&((int16_t *)block_ptr)[num_samples], 0,
               (I2S_FRAME_SAMPLES - num_samples) * sizeof(int16_t));
    }

    // Goi ham ghi i2s sau do giai phong block do sau khi cap phat xong
    ret = i2s_write(i2s_dev, block_ptr, I2S_BLOCK_SIZE);
    if (ret != 0) {
        LOG_ERR("Loi ghi I2S: %d\n", ret);
        k_mem_slab_free(&i2s_mem_slab, block_ptr);
        return ret;
    }

    // Nap pcm 1 block vao hang doi truoc khi I2S chinh thuc chay, tranh loi i2s -12 (do chua co rawdata ma da bat phat am thanh)
    if (!s_stream_started) {
        s_frames_queued_before_start++;
        if (s_frames_queued_before_start >= MIN_BUFFERS_BEFORE_START) {
            ret = i2s_trigger(i2s_dev, I2S_DIR_TX, I2S_TRIGGER_START);
            if (ret != 0) {
                LOG_ERR("Loi start I2S: %d\n", ret);
                return ret;
            }
            // Neu 1 block da co pcm thi moi phat am thanh
            s_stream_started = true;
        }
    }

    return 0;
}

// Dung phat am thanh
int audio_output_stop(void)
{
    s_stream_started = false;
    s_frames_queued_before_start = 0;
    return i2s_trigger(i2s_dev, I2S_DIR_TX, I2S_TRIGGER_DRAIN);
}

/* Callback duoc goi cho MOI frame sau khi decode xong - chuyen tiep
 * PCM sang audio_output de phat ra loa ngay. */
static void on_amrwb_frame_decoded(const int16_t *pcm, size_t num_samples)             
{
    audio_output_write_frame(pcm, num_samples);
}

// Ham decode va phat am thanh
void decode_work_handler()
{
    if (amr_wb_decoder_init() != 0) {
        LOG_ERR("Loi khoi tao decoder AMR-WB\n");
        return;
    }

    // Bat dau phat am thanh
    audio_output_start();

    // Decode va phat am thanh
    // int frame_count = amr_wb_decode_bitstream(canh_bao_thao_amrwb_bitstream, CANH_BAO_THAO_DATA_SIZE, on_amrwb_frame_decoded);
    amr_wb_decode_bitstream(canh_bao_nga_amrwb_bitstream, CANH_BAO_NGA_DATA_SIZE, on_amrwb_frame_decoded);

    // Dung phat am thanh
    audio_output_stop();
    amr_wb_decoder_deinit();
}