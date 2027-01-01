/* Which transmitters the CSI callback listens to: a fixed filter_mac, the
 * access point this node is joined to (filter_joined_ap), or everyone.
 *
 * Includes the production csi_collector.c, so the test and the firmware
 * cannot disagree. Build and run: make run_ap_filter */
#include "../main/csi_collector.c"
#include <assert.h>

nvs_config_t g_nvs_config;

static const uint8_t UNIT_A[6]  = {0x02, 0, 0, 0, 0, 0xAA};
static const uint8_t UNIT_B[6]  = {0x02, 0, 0, 0, 0, 0xBB};
static const uint8_t STRANGER[6] = {0x02, 0, 0, 0, 0, 0xCC};

/* Load settings the way app_main() does, before WiFi starts. */
static void load(bool follow, const uint8_t *fixed)
{
    memset(&g_nvs_config, 0, sizeof(g_nvs_config));
    g_nvs_config.filter_joined_ap = follow ? 1 : 0;
    if (fixed) {
        g_nvs_config.filter_mac_set = 1;
        memcpy(g_nvs_config.filter_mac, fixed, 6);
    }
    atomic_store(&s_joined_ap_slot, -1);
    csi_collector_set_node_id(1);
}

int main(void)
{
    /* Default: unchanged. Every transmitter is used, joined or not. */
    load(false, NULL);
    assert(csi_source_allowed(UNIT_A) && csi_source_allowed(STRANGER));
    csi_collector_set_joined_ap(UNIT_A);
    assert(csi_source_allowed(UNIT_A) && csi_source_allowed(STRANGER));

    /* Following: nothing is dropped until an AP is known. */
    load(true, NULL);
    assert(csi_source_allowed(UNIT_A) && csi_source_allowed(STRANGER));

    /* Then only the joined AP counts. */
    csi_collector_set_joined_ap(UNIT_A);
    assert(csi_source_allowed(UNIT_A));
    assert(!csi_source_allowed(UNIT_B) && !csi_source_allowed(STRANGER));

    /* The mesh case that broke filter_mac: the node joins another unit, and
     * goes back. The filter follows each time. */
    csi_collector_set_joined_ap(UNIT_B);
    assert(csi_source_allowed(UNIT_B) && !csi_source_allowed(UNIT_A));
    csi_collector_set_joined_ap(UNIT_A);
    assert(csi_source_allowed(UNIT_A) && !csi_source_allowed(UNIT_B));

    /* Joining the same unit again (a short dropout) changes nothing. */
    csi_collector_set_joined_ap(UNIT_A);
    assert(csi_source_allowed(UNIT_A) && !csi_source_allowed(UNIT_B));

    /* A fixed filter_mac wins over following. */
    load(true, UNIT_B);
    csi_collector_set_joined_ap(UNIT_A);
    assert(csi_source_allowed(UNIT_B) && !csi_source_allowed(UNIT_A));

    puts("PASS: CSI source filter (everyone, fixed MAC, joined access point)");
    return 0;
}
