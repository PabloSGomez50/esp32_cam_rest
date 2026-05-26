#ifndef ESPIDF_PWM_H
#define ESPIDF_PWM_H

#include "driver/ledc.h"

#define PWM_TIMER_NUM LEDC_TIMER_1
#define PWM_TIMER_RESOLUTION LEDC_TIMER_14_BIT // 10-bit resolution
// #define PWM_MAX_DUTY ((1 << PWM_TIMER_RESOLUTION) - 1) // Max duty for 10-bit resolution
#define PWM_MAX_DUTY 2116
#define PWM_MIN_WRAP 546
#define PWM_TIMER_FREQ_HZ 50

#define PWM_A_CHANNEL LEDC_CHANNEL_0
#define PWM_B_CHANNEL LEDC_CHANNEL_1


void init_pwm_timer(uint16_t freq_hz, ledc_timer_t timer_num);
void init_pwm_channel(ledc_channel_config_t *pwm_ch, int gpio_num, ledc_channel_t channel, ledc_timer_t timer_num);
void set_pwm_duty(ledc_channel_config_t *pwm_ch, uint16_t duty);
uint16_t angle_to_wrap(uint8_t angle);

#endif // ESPIDF_PWM_H