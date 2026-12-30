#pragma once
#include <stdint.h>

#define JC8048_PWM_BITS 12
#define JC8048_PWM_MAX ((1u << JC8048_PWM_BITS) - 1u)

/* Preserve the measured knee at 5% slider / 80% PWM. Round only once,
 * in timer ticks: truncating duty to whole percentages loses 75 steps. */
static inline uint32_t jc8048_backlight_duty(int pct)
{
    if (pct <= 0) return 0;
    if (pct >= 100) return JC8048_PWM_MAX;
    if (pct <= 5) return (JC8048_PWM_MAX * 4u * pct + 12u) / 25u;
    return (JC8048_PWM_MAX * (4u * 95u + (pct - 5)) + 237u) / (5u * 95u);
}
