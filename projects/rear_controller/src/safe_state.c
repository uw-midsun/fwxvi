/************************************************************************************************
 * @file    safe_state.c
 *
 * @brief   safe_state
 *
 * @date    2026-11-28
 * @author  Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */
#include <stdint.h>

/* Inter-component Headers */
#include "rear_controller.h"
#include "rear_controller_safety_limits.h"
#include "relays.h"
#include "safe_state.h"
#include "status.h"
#include "tasks.h"

/* Intra-component Headers */

static RearControllerStorage *s_storage;
static SafeState s_state;
static TickType_t s_started_at;
static TickType_t s_timeout_ticks;

StatusCode safe_state_init(RearControllerStorage *storage) {
  if (storage == NULL) {
    return STATUS_CODE_INVALID_ARGS;
  }

  s_storage = storage;
  s_state = SAFE_STATE_IDLE;

  return STATUS_CODE_OK;
}

StatusCode safe_state_schedule(uint32_t duration_ms) {
  if (s_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  taskENTER_CRITICAL();

  if (s_state == SAFE_STATE_IDLE) {
    s_started_at = xTaskGetTickCount();
    s_state = SAFE_STATE_WAIT_CURRENT;
    s_timeout_ticks = pdMS_TO_TICKS(duration_ms);
  }

  taskEXIT_CRITICAL();

  return STATUS_CODE_OK;
}

StatusCode safe_state_run() {
  if (s_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  taskENTER_CRITICAL();
  SafeState state = s_state;
  TickType_t start = s_started_at;
  TickType_t timeout = s_timeout_ticks;
  taskEXIT_CRITICAL();

  if (state == SAFE_STATE_IDLE || state == SAFE_STATE_COMPLETE) {
    return STATUS_CODE_OK;
  }

  TickType_t now = xTaskGetTickCount();

  /* If timeout */
  if ((TickType_t)(now - start) >= timeout) {
    StatusCode status = relays_reset();
    s_state = status == STATUS_CODE_OK ? SAFE_STATE_COMPLETE : SAFE_STATE_FAILED;
    return status;
  }

  switch (state) {
    case SAFE_STATE_WAIT_CURRENT:
      float current = s_storage->pack_current;

      //? Could check motor and elmar current from CAN, keeping it simple for now
      if (current > -SAFE_STATE_CURRENT_THRESHOLD_A && current < SAFE_STATE_CURRENT_THRESHOLD_A) {
        relays_open_motor();
        relays_open_solar();

        s_state = SAFE_STATE_WAIT_MOTOR_SOLAR_OPEN;
      }
      break;
    case SAFE_STATE_WAIT_MOTOR_SOLAR_OPEN:
      //? In case we want a delay here, technically will run 20ms after since in fast cycle
      relays_open_pos();
      relays_open_neg();
      s_state = SAFE_STATE_COMPLETE;
      break;

    default:
      s_state = SAFE_STATE_FAILED;
      relays_reset();
      return STATUS_CODE_INTERNAL_ERROR;
  }

  return STATUS_CODE_OK;
}

StatusCode safe_state_reset() {
  if (s_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  taskENTER_CRITICAL();
  StatusCode status = STATUS_CODE_INCOMPLETE;
  if (s_state == SAFE_STATE_COMPLETE) {
    s_state = SAFE_STATE_IDLE;
    status = STATUS_CODE_OK;
  }
  taskEXIT_CRITICAL();

  return status;
}
