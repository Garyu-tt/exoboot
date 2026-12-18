#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "../exoboot/remote/linux_direct14_lab.h"

int main(void)
{
    assert(linux_direct14_lab_start_request_allowed(12,
        LINUX_DIRECT14_LAB_VERSION, LINUX_DIRECT14_LAB_TIMEOUT_MS));
    assert(!linux_direct14_lab_start_request_allowed(8,
        LINUX_DIRECT14_LAB_VERSION, LINUX_DIRECT14_LAB_TIMEOUT_MS));
    assert(!linux_direct14_lab_start_request_allowed(12,
        LINUX_DIRECT14_LAB_VERSION + 1, LINUX_DIRECT14_LAB_TIMEOUT_MS));
    assert(!linux_direct14_lab_start_request_allowed(12,
        LINUX_DIRECT14_LAB_VERSION, LINUX_DIRECT14_LAB_TIMEOUT_MS - 1));

    const struct ab_state legacy = {.good = 1, .trial = 0};
    const struct ab_state reversed = {.good = 0, .trial = 1};
    const struct ab_state inactive = {.good = 1, .trial = 2};
    assert(linux_direct14_lab_trial_allowed(&legacy, UINT32_C(0xa0)));
    assert(!linux_direct14_lab_trial_allowed(&reversed, UINT32_C(0xa0)));
    assert(!linux_direct14_lab_trial_allowed(&inactive, UINT32_C(0xa0)));
    assert(!linux_direct14_lab_trial_allowed(&legacy, UINT32_C(0xb0)));

    assert(linux_direct14_lab_ownership_allowed(1, 1, 1, 1));
    assert(!linux_direct14_lab_ownership_allowed(0, 1, 1, 1));
    assert(!linux_direct14_lab_ownership_allowed(1, 0, 1, 1));
    assert(!linux_direct14_lab_ownership_allowed(1, 1, 0, 1));
    assert(!linux_direct14_lab_ownership_allowed(1, 1, 1, 0));

    assert(LINUX_DIRECT14_LAB_STATUS_BYTES == 300);
    assert(LINUX_DIRECT14_LAB_ERROR_CHAINLOADER_BUSY == 24);
    puts("Linux direct profile14 bounded lab policy: PASS");
    return 0;
}
