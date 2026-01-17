#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/sensor.h>
#include <string.h>

#define DEVICE_NAME "CRT001"
#define UPDATE_INTERVAL_MIN  30  /* Update all values every 30 minutes */
#define ADC_SAMPLES          8   /* Number of ADC samples to average */
#define TEMP_SAMPLES         4   /* Number of temperature samples to average */

/* ADC Configuration - use devicetree channel specification via zephyr,user node */
#if !DT_NODE_EXISTS(DT_PATH(zephyr_user)) || \
    !DT_NODE_HAS_PROP(DT_PATH(zephyr_user), io_channels)
#error "No zephyr,user node with io-channels property found in devicetree"
#endif
static const struct adc_dt_spec adc_channel = ADC_DT_SPEC_GET_BY_IDX(DT_PATH(zephyr_user), 0);

/* Temperature sensor */
static const struct device *temp_dev;

static int16_t adc_buffer[1];

/* 
 * Eddystone-TLM Beacon Format
 * nRF Connect automatically parses this and displays:
 *   - Battery voltage in mV
 *   - Temperature in °C
 *   - Advertising count
 *   - Uptime
 *
 * Frame format (14 bytes):
 *   Byte 0:    Frame Type (0x20 = TLM)
 *   Byte 1:    Version (0x00)
 *   Bytes 2-3: Battery voltage in mV (big-endian)
 *   Bytes 4-5: Temperature (8.8 fixed-point, big-endian)
 *   Bytes 6-9: Advertising PDU count (big-endian)
 *   Bytes 10-13: Time since boot in 0.1s units (big-endian)
 */
#define EDDYSTONE_UUID 0xFEAA

static uint8_t eddystone_tlm[] = {
    0x20,       /* Frame Type: TLM */
    0x00,       /* Version */
    0x00, 0x00, /* Battery voltage (mV, big-endian) */
    0x00, 0x00, /* Temperature (8.8 fixed-point, big-endian) */
    0x00, 0x00, 0x00, 0x00, /* ADV count (big-endian) */
    0x00, 0x00, 0x00, 0x00, /* Time since boot in 0.1s (big-endian) */
};

/* Eddystone Service UUID for advertising */
static uint8_t eddystone_svc_data[sizeof(eddystone_tlm) + 2];

static uint32_t adv_count = 0;

static struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA(BT_DATA_NAME_COMPLETE, DEVICE_NAME, sizeof(DEVICE_NAME) - 1),
    BT_DATA(BT_DATA_SVC_DATA16, eddystone_svc_data, sizeof(eddystone_svc_data)),
};

static struct bt_le_adv_param adv_param = {
    .id = BT_ID_DEFAULT,
    .options = BT_LE_ADV_OPT_USE_IDENTITY,
    .interval_min = 3040,  /* ~1.9 seconds (3040 * 0.625ms) */
    .interval_max = 3360,  /* ~2.1 seconds (3360 * 0.625ms) */
};

/**
 * @brief Read ADC with oversampling and convert to millivolts
 * @return Voltage in millivolts, or -1 on error
 */
int read_adc_voltage_mv(void)
{
    int err;
    int32_t sum = 0;

    struct adc_sequence sequence = {
        .buffer = adc_buffer,
        .buffer_size = sizeof(adc_buffer),
    };

    adc_sequence_init_dt(&adc_channel, &sequence);

    /* Take multiple samples and average */
    for (int i = 0; i < ADC_SAMPLES; i++) {
        err = adc_read_dt(&adc_channel, &sequence);
        if (err) {
            return -1;
        }
        sum += adc_buffer[0];
    }

    /* Average and convert to millivolts
     * Formula: voltage_mv = (600mV * 6 * raw) / 4096
     */
    return ((int32_t)600 * 6 * sum) / (4096 * ADC_SAMPLES);
}

/**
 * @brief Read CPU die temperature with oversampling
 * @return Temperature in 0.01°C units, or 0 on error
 */
int16_t read_temperature_centi_c(void)
{
    struct sensor_value temp_val;
    int32_t sum = 0;
    int valid_samples = 0;

    /* Take multiple samples and average */
    for (int i = 0; i < TEMP_SAMPLES; i++) {
        if (sensor_sample_fetch(temp_dev) < 0) {
            continue;
        }
        if (sensor_channel_get(temp_dev, SENSOR_CHAN_DIE_TEMP, &temp_val) < 0) {
            continue;
        }
        /* Convert to centi-degrees and accumulate */
        sum += temp_val.val1 * 100 + temp_val.val2 / 10000;
        valid_samples++;
    }

    if (valid_samples == 0) {
        return 0;
    }

    return (int16_t)(sum / valid_samples);
}

/**
 * @brief Update BLE advertisement (Eddystone-TLM format)
 */
void update_advertisement(int16_t voltage_mv, int16_t temp_centi_c)
{
    uint32_t uptime_100ms = k_uptime_get() / 100;  /* Time in 0.1s units */

    adv_count++;

    /* Frame type and version */
    eddystone_tlm[0] = 0x20;
    eddystone_tlm[1] = 0x00;

    /* Battery voltage in mV (big-endian) */
    eddystone_tlm[2] = (voltage_mv >> 8) & 0xFF;
    eddystone_tlm[3] = voltage_mv & 0xFF;

    /* Temperature in 8.8 fixed-point format (big-endian) */
    int8_t temp_int = temp_centi_c / 100;
    uint8_t temp_frac = ((temp_centi_c % 100) * 256) / 100;
    eddystone_tlm[4] = (uint8_t)temp_int;
    eddystone_tlm[5] = temp_frac;

    /* ADV count (big-endian) */
    eddystone_tlm[6] = (adv_count >> 24) & 0xFF;
    eddystone_tlm[7] = (adv_count >> 16) & 0xFF;
    eddystone_tlm[8] = (adv_count >> 8) & 0xFF;
    eddystone_tlm[9] = adv_count & 0xFF;

    /* Uptime in 0.1s units (big-endian) */
    eddystone_tlm[10] = (uptime_100ms >> 24) & 0xFF;
    eddystone_tlm[11] = (uptime_100ms >> 16) & 0xFF;
    eddystone_tlm[12] = (uptime_100ms >> 8) & 0xFF;
    eddystone_tlm[13] = uptime_100ms & 0xFF;

    /* Prepend Eddystone UUID (0xFEAA, little-endian) */
    eddystone_svc_data[0] = 0xAA;
    eddystone_svc_data[1] = 0xFE;
    memcpy(&eddystone_svc_data[2], eddystone_tlm, sizeof(eddystone_tlm));

    /* Update advertising data */
    bt_le_adv_update_data(ad, ARRAY_SIZE(ad), NULL, 0);
}

int main(void)
{
    int err;

    /* Initialize temperature sensor */
    temp_dev = DEVICE_DT_GET(DT_NODELABEL(temp));

    /* Setup ADC channel */
    if (adc_is_ready_dt(&adc_channel)) {
        adc_channel_setup_dt(&adc_channel);
    }

    /* Initialize Bluetooth */
    err = bt_enable(NULL);
    if (err) {
        return 0;
    }

    /* Initial sensor read and advertisement update */
    update_advertisement(read_adc_voltage_mv(), read_temperature_centi_c());

    /* Start advertising */
    err = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0);
    if (err) {
        return 0;
    }

    /* Update all values every 30 minutes */
    for (;;) {
        k_sleep(K_MINUTES(UPDATE_INTERVAL_MIN));
        update_advertisement(read_adc_voltage_mv(), read_temperature_centi_c());
    }
}