#include "esp_log.h"

static const char *TAG = "rava_net_harness";

void app_main(void)
{
    /*
     * This project exists to compile the production network_service and
     * exercise its pure-C policy in host tests. It deliberately does not
     * start the modem or touch physical hardware.
     */
    ESP_LOGI(TAG, "A7670E network-service harness build; hardware startup disabled");
}
