
#include "espidf_pwm.h"

void init_pwm_timer(uint16_t freq_hz, ledc_timer_t timer_num) {

    ledc_timer_config_t ledc_timer = {
        .duty_resolution = PWM_TIMER_RESOLUTION,
        .freq_hz = freq_hz,
        .speed_mode = LEDC_HIGH_SPEED_MODE,
        .timer_num = timer_num,
        .clk_cfg = LEDC_AUTO_CLK,
    };

    ledc_timer_config(&ledc_timer);
}

void init_pwm_channel(ledc_channel_config_t *pwm_ch, int gpio_num, ledc_channel_t channel, ledc_timer_t timer_num) {
    pwm_ch->channel = channel;
    pwm_ch->duty = 0;
    pwm_ch->gpio_num = gpio_num;
    pwm_ch->speed_mode = LEDC_HIGH_SPEED_MODE;
    pwm_ch->hpoint = 0;
    pwm_ch->timer_sel = timer_num;
    ledc_channel_config(pwm_ch);
}

void set_pwm_duty(ledc_channel_config_t *pwm_ch, uint16_t duty) {
    if (duty > PWM_MAX_DUTY) {
        duty = PWM_MAX_DUTY; // Limit to 10-bit resolution
    }

    ledc_set_duty(pwm_ch->speed_mode, pwm_ch->channel, duty);
    ledc_update_duty(pwm_ch->speed_mode, pwm_ch->channel);
}


uint16_t angle_to_wrap(uint8_t angle)
{
    if (angle < 0 || angle > 180)
    {
        return PWM_MAX_DUTY / 2; // Invalid angle, return 0 wrap value
    }
    // Convert the angle to a wrap value based on the PWM configuration
    uint16_t pwm_range = PWM_MAX_DUTY - PWM_MIN_WRAP; // Calculate the range of the PWM signal
    return (uint16_t)((angle * pwm_range / 180.0f) + PWM_MIN_WRAP);
}