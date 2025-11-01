#include "modem.h"

#include <zephyr/kernel.h>
#include <ctype.h>
#include <stdlib.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(modem_chat_test);

int modem_chat_test(void)
{
    static const struct device *modem = {DEVICE_DT_GET(DT_ALIAS(modem))};
    struct modem_cellular_data *modem_cellular_data = (struct modem_cellular_data *) modem->data;
    int ret = setup_sms(&modem_cellular_data->chat);
	if (ret < 0) return -1;
	return 0;
}
