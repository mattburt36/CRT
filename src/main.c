#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>

#define DEVICE_NAME "CRT001"

static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA(BT_DATA_NAME_COMPLETE, DEVICE_NAME, sizeof(DEVICE_NAME) - 1),
};

static struct bt_le_adv_param adv_param = {
    .id = BT_ID_DEFAULT,
    .options = BT_LE_ADV_OPT_USE_IDENTITY,
    .interval_min = 6400, /* 4000ms (units of 0.625ms) */
    .interval_max = 6400, /* 4000ms (units of 0.625ms) */
};

int main(void)
{
    int err = bt_enable(NULL);
    if (err) {
        return 0;
    }
    
    err = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0);
    if (err) {
        return 0;
    }
    
    return 0;
}