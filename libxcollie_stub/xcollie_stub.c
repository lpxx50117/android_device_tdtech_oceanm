/*
 * OEM wifi@1.2-service DT_NEEDED libxcollie.so (Huawei watchdog). Real
 * libxcollie pulls missing libhiview.so and aborts at link time. Stub the
 * three symbols the HAL references so wifi_ext can start.
 */
#include <stdint.h>

int xcollie_init(void) {
    return 0;
}

void xcollie_end(int id) {
    (void)id;
}

int __xcollie_start_ex(const char* name, int timeout, void* func, void* arg) {
    (void)name;
    (void)timeout;
    (void)func;
    (void)arg;
    return 0;
}
