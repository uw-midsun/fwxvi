/************************************************************************************************
 * @file   horn_driver.c
 *
 * @brief  Header file for horn_driver
 *
 * @date   2026-11-25
 * @author Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>

/* Inter-component Headers */
#include "status.h"
#include "log.h"

/* Intra-component Headers */
#include "horn_driver.h"
#define PERIOD_MS 250      // 4kHz
// macros
GpioAddress Q1 = {
  .pin = TIM1_CH1,
  .port = GPIO_PORT_A,
};
GpioAddress Q3 = {
  .pin = TIM1_CH1N,
  .port = GPIO_PORT_A,
};
GpioAddress Q2 = {
  .pin = TIM1_CH2,
  .port = GPIO_PORT_A,
};
GpioAddress Q4 = {
  .pin = TIM1_CH2N,
  .port = GPIO_PORT_B,
};

static TIM_HandleTypeDef h_timer = {0U};

static TIM_OC_InitTypeDef s_config_ch2 = {
  //TIM_OCMODE_TIMING is default
  //TIM_OCMODE_PWM2 is the polarity inversion if we want to use it
  .OCMode = TIM_OCMODE_PWM2,
  //currently for 50% duty cycle the ARR is 19999.
  .Pulse = 9999U,
  .OCPolarity = TIM_OCPOLARITY_HIGH, // inverse polarity for 180 phase shift
  .OCNPolarity = TIM_OCNPOLARITY_HIGH,
  .OCFastMode = TIM_OCFAST_DISABLE,
  .OCIdleState = TIM_OCIDLESTATE_RESET,
  .OCNIdleState = TIM_OCNIDLESTATE_RESET,
};

static TIM_OC_InitTypeDef s_config_ch1 = {
  .OCMode = TIM_OCMODE_PWM1,
  .Pulse = 9999U,
  .OCPolarity = TIM_OCPOLARITY_HIGH,
  .OCNPolarity = TIM_OCNPOLARITY_HIGH,
  .OCFastMode = TIM_OCFAST_DISABLE,
  .OCIdleState = TIM_OCIDLESTATE_RESET,
  .OCNIdleState = TIM_OCNIDLESTATE_RESET,
};

// calculated using 5 microseconds of deadtime
static TIM_BreakDeadTimeConfigTypeDef bdtr_config = {
  .OffStateRunMode = TIM_OSSR_DISABLE,
  .OffStateIDLEMode = TIM_OSSI_DISABLE,
  .LockLevel = TIM_LOCKLEVEL_OFF,
  .DeadTime = 0xD2,
  .BreakState = TIM_BREAK_DISABLE,
  .BreakPolarity = TIM_BREAKPOLARITY_HIGH,
  .BreakFilter = 0,
  .Break2State = TIM_BREAK2_DISABLE,
  .Break2Polarity = TIM_BREAK2POLARITY_HIGH,
  .Break2Filter = 0,
  .AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE,
};


StatusCode horn_driver_init() {
  gpio_init_pin_af(&Q1, GPIO_INPUT_PULL_DOWN, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q3, GPIO_INPUT_PULL_DOWN, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q2, GPIO_INPUT_PULL_DOWN, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q4, GPIO_INPUT_PULL_DOWN, GPIO_ALT1_TIM1);
  
  h_timer.Instance = TIM1;
  h_timer.Init.Prescaler = 0U; // some number need to figure out;
  h_timer.Init.CounterMode = TIM_COUNTERMODE_UP; 
  h_timer.Init.Period    = 19999U;
  h_timer.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1; 
  h_timer.Init.AutoReloadPreload =TIM_AUTORELOAD_PRELOAD_ENABLE;

  HAL_TIM_OC_ConfigChannel(&h_timer,&s_config_ch1, TIM1_CH1);
  HAL_TIM_OC_ConfigChannel(&h_timer, &s_config_ch2, TIM1_CH2);

  HAL_TIMEx_ConfigBreakDeadTime(&h_timer,&bdtr_config);

  if (HAL_TIM_Base_Init(&h_timer) != HAL_OK) {
    LOG_DEBUG("Error in HAL init\r\n");
    return STATUS_CODE_INTERNAL_ERROR;
  }
  
  if (HAL_TIM_PWM_Init(&h_timer) != HAL_OK) {
    LOG_DEBUG("Error in PWM init");
    return STATUS_CODE_INTERNAL_ERROR;
  }
  __HAL_TIM_MOE_ENABLE(&h_timer);

  HAL_TIM_PWM_Start(&h_timer, TIM1_CH1);
  HAL_TIMEx_PWMN_Start(&h_timer,TIM1_CH1); // do we need to do TIM1_CH1N?
  HAL_TIM_PWM_Start(&h_timer, TIM1_CH2);
  HAL_TIMEx_PWMN_Start(&h_timer, TIM1_CH2); // same question as above
  return STATUS_CODE_UNIMPLEMENTED;
}

StatusCode horn_driver_enable(bool is_enabled) {
  return STATUS_CODE_UNIMPLEMENTED;
}



/** @} */