/* cc -std=c11 tests/test_jc8048_backlight.c -o /tmp/test_bl && /tmp/test_bl */
#include <assert.h>
#include <stdio.h>
#include "../src/bsp/esp32/jc8048_backlight.h"

int main(void)
{
    assert(jc8048_backlight_duty(-1) == 0);
    assert(jc8048_backlight_duty(0) == 0);
    assert(jc8048_backlight_duty(5) == 3276);
    assert(jc8048_backlight_duty(100) == 4095);
    assert(jc8048_backlight_duty(101) == 4095);
    for (int pct = 1; pct <= 100; ++pct) {
        int step = (int)jc8048_backlight_duty(pct) - (int)jc8048_backlight_duty(pct - 1);
        if (pct <= 5) assert(step == 655 || step == 656);
        else assert(step == 8 || step == 9);
    }
    printf("PWM OK: 85%%=%u, 86%%=%u of %u\n", (unsigned)jc8048_backlight_duty(85),
           (unsigned)jc8048_backlight_duty(86), (unsigned)JC8048_PWM_MAX);
    return 0;
}
