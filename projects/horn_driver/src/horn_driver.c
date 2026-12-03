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
#include "delay.h"

/* Intra-component Headers */
#include "horn_driver.h"
#define PERIOD_MS 1      // 4kHz
// gpio pins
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

// dma for each channel
static DMA_HandleTypeDef s_DMA_ch1 = { 0U };
static DMA_HandleTypeDef s_DMA_ch2 = { 0U };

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

MosfetState get_mosfet_state() {
  GpioState Q1_state = gpio_get_state(&Q1);  // Q1
  GpioState Q3_state = gpio_get_state(&Q3);  // Q3
  GpioState Q2_state = gpio_get_state(&Q2);  // Q2
  GpioState Q4_state = gpio_get_state(&Q4);  // Q4

  if (Q1_state == GPIO_STATE_HIGH && Q4_state == GPIO_STATE_HIGH) {
    return Q1_Q4_ON;
  } else if (Q2_state == GPIO_STATE_HIGH && Q3_state == GPIO_STATE_HIGH) {
    return Q2_Q3_ON;
  }
  return ALL_OFF;
}

StatusCode horn_driver_init() {
  __HAL_RCC_TIM1_CLK_ENABLE();

  gpio_init_pin_af(&Q1, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q3, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q2, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q4, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);
  
  h_timer.Instance = TIM1;
  h_timer.Init.Prescaler = 0U; 
  h_timer.Init.CounterMode = TIM_COUNTERMODE_UP; 
  h_timer.Init.Period    = 19999U; // from docs
  h_timer.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1; 
  h_timer.Init.AutoReloadPreload =TIM_AUTORELOAD_PRELOAD_ENABLE;

  // /* DMA initialization CH1*/
  // s_DMA_ch1.Instance = DMA1_Channel1;
  // s_DMA_ch1.Init.Request = DMA_REQUEST_0;
  // s_DMA_ch1.Init.Direction = DMA_MEMORY_TO_PERIPH;
  // //s_DMA_ch1.Init.Direction = DMA_PERIPH_TO_MEMORY; default
  // s_DMA_ch1.Init.PeriphInc = DMA_PINC_DISABLE;
  // s_DMA_ch1.Init.MemInc = DMA_MINC_ENABLE;
  // //s_DMA_ch1.Init.MemInc = DMA_MINC_DISABLE; default
  // s_DMA_ch1.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  // s_DMA_ch1.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD; /**< Buffer is uint16_t */
  // //s_DMA_ch1.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE; default
  // s_DMA_ch1.Init.Mode = DMA_NORMAL;
  // s_DMA_ch1.Init.Priority = DMA_PRIORITY_HIGH;

  // /* DMA initialization CH2*/
  // s_DMA_ch2.Instance = DMA1_Channel2;
  // s_DMA_ch2.Init.Request = DMA_REQUEST_0;
  // s_DMA_ch2.Init.Direction = DMA_MEMORY_TO_PERIPH;
  // //s_DMA_ch2.Init.Direction = DMA_PERIPH_TO_MEMORY; default
  // s_DMA_ch2.Init.PeriphInc = DMA_PINC_DISABLE;
  // s_DMA_ch2.Init.MemInc = DMA_MINC_ENABLE;
  // //s_DMA_ch2.Init.MemInc = DMA_MINC_DISABLE; default
  // s_DMA_ch2.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  // s_DMA_ch2.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD; /**< Buffer is uint16_t */
  // //s_DMA_ch2.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE; default
  // s_DMA_ch2.Init.Mode = DMA_NORMAL;
  // s_DMA_ch2.Init.Priority = DMA_PRIORITY_HIGH;

  

  // if (HAL_DMA_Init(&s_DMA_ch1) != HAL_OK) {
  //   LOG_DEBUG("Error in DMA init CH1\r\n");
  //   return STATUS_CODE_INTERNAL_ERROR;
  // }
  
  // if (HAL_DMA_Init(&s_DMA_ch2) != HAL_OK) {
  //   LOG_DEBUG("Error in DMA init CH2\r\n");
  //   return STATUS_CODE_INTERNAL_ERROR;
  // }

  if (HAL_TIM_PWM_Init(&h_timer) != HAL_OK) {
    LOG_DEBUG("Error in PWM init");
    return STATUS_CODE_INTERNAL_ERROR;
  }

  if (HAL_TIM_Base_Init(&h_timer) != HAL_OK) {
    LOG_DEBUG("Error in HAL init\r\n");
    return STATUS_CODE_INTERNAL_ERROR;
  }
  /*configs for channels and break dead time*/

  // output compare config for channel 1 and 2
  if (HAL_TIM_OC_ConfigChannel(&h_timer,&s_config_ch1, TIM_CHANNEL_1) != HAL_OK) {
    LOG_DEBUG("Error in OC config channel 1");
    return STATUS_CODE_INTERNAL_ERROR;
  }

  if (HAL_TIM_OC_ConfigChannel(&h_timer, &s_config_ch2, TIM_CHANNEL_2) != HAL_OK) {
    LOG_DEBUG("Error in OC config channel 2");
    return STATUS_CODE_INTERNAL_ERROR;
  }

  // pwm config for channel 1 and 2
  if (HAL_TIM_PWM_ConfigChannel(&h_timer, &s_config_ch1, TIM_CHANNEL_1) != HAL_OK) {
    LOG_DEBUG("Error in PWM config channel 1");
    return STATUS_CODE_INTERNAL_ERROR;
  }
  if (HAL_TIM_PWM_ConfigChannel(&h_timer, &s_config_ch2, TIM_CHANNEL_2) != HAL_OK) {
    LOG_DEBUG("Error in PWM config channel 2");
    return STATUS_CODE_INTERNAL_ERROR;
  }

  if (HAL_TIMEx_ConfigBreakDeadTime(&h_timer,&bdtr_config) != HAL_OK) {
    LOG_DEBUG("Error in Break Dead Time config");
    return STATUS_CODE_INTERNAL_ERROR;
  }

  // __HAL_LINKDMA(&h_timer, hdma[TIM_DMA_ID_CC1], s_DMA_ch1);
  // __HAL_LINKDMA(&h_timer, hdma[TIM_DMA_ID_CC2], s_DMA_ch2);

  __HAL_TIM_MOE_ENABLE(&h_timer);
  HAL_TIM_Base_Start_IT(&h_timer);

  HAL_TIM_PWM_Start(&h_timer, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Start(&h_timer,TIM_CHANNEL_1); // do we need to do TIM1_CH1N?
  HAL_TIM_PWM_Start(&h_timer, TIM_CHANNEL_2);
  HAL_TIMEx_PWMN_Start(&h_timer, TIM_CHANNEL_2); // same question as above
  return STATUS_CODE_OK;
}

void delay_us(uint32_t us) {
  __HAL_TIM_SET_COUNTER(&h_timer, 0);  // set the counter value a 0
  while (__HAL_TIM_GET_COUNTER(&h_timer) < us);  // wait for the
}

void lowkey_ded_time() {
  delay_s(PERIOD_MS);
  gpio_set_state(&Q1, GPIO_STATE_LOW);
  gpio_set_state(&Q4, GPIO_STATE_LOW);
  gpio_set_state(&Q2, GPIO_STATE_LOW);
  gpio_set_state(&Q3, GPIO_STATE_LOW); 
  delay_s(PERIOD_MS);
}

void turn_on() {
  gpio_init_pin_af(&Q1, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q3, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q2, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);
  gpio_init_pin_af(&Q4, GPIO_OUTPUT_PUSH_PULL, GPIO_ALT1_TIM1);

  gpio_set_state(&Q1, GPIO_STATE_HIGH);
  gpio_set_state(&Q4, GPIO_STATE_HIGH);
  gpio_set_state(&Q2, GPIO_STATE_LOW);
  gpio_set_state(&Q3, GPIO_STATE_LOW);
  lowkey_ded_time();
  gpio_set_state(&Q4, GPIO_STATE_LOW);
  gpio_set_state(&Q1, GPIO_STATE_LOW);
  gpio_set_state(&Q2, GPIO_STATE_HIGH);
  gpio_set_state(&Q3, GPIO_STATE_HIGH);
  lowkey_ded_time();
}

StatusCode horn_driver_enable(bool is_enabled) {
  return STATUS_CODE_UNIMPLEMENTED;
}



/** @} */