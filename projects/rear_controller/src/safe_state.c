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
static SafeStateMode s_mode;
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

StatusCode safe_state_schedule(SafeStateMode mode, uint32_t duration_ms) {
  if (s_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }
  StatusCode status = STATUS_CODE_OK;
  taskENTER_CRITICAL();

  if (mode == SAFE_STATE_MODE_OPEN_ALL && duration_ms == 0U) {
    s_mode = mode;
    status = relays_reset();
    s_state = (status == STATUS_CODE_OK) ? SAFE_STATE_COMPLETE : SAFE_STATE_FAILED;

  } else if (s_state == SAFE_STATE_IDLE || (mode == SAFE_STATE_MODE_OPEN_ALL && s_mode == SAFE_STATE_MODE_OPEN_MOTOR_ONLY)) {
    /* Second condition allows for a fault to preempt a drive to neutral request */
    s_mode = mode;
    s_started_at = xTaskGetTickCount();
    s_state = SAFE_STATE_WAIT_CURRENT;
    s_timeout_ticks = pdMS_TO_TICKS(duration_ms);

  } else if (mode != s_mode) {
    status = STATUS_CODE_INCOMPLETE;
  }

  taskEXIT_CRITICAL();

  return status;
}

StatusCode safe_state_run(void) {
  if (s_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  StatusCode status = STATUS_CODE_OK;

  taskENTER_CRITICAL();

  if (s_state == SAFE_STATE_FAILED) {
    status = STATUS_CODE_INTERNAL_ERROR;

  } else if (s_state == SAFE_STATE_WAIT_CURRENT || s_state == SAFE_STATE_WAIT_MOTOR_SOLAR_OPEN) {
    bool motor_only = (s_mode == SAFE_STATE_MODE_OPEN_MOTOR_ONLY);
    TickType_t now = xTaskGetTickCount();
    SafeState next_state = SAFE_STATE_COMPLETE;

    if ((TickType_t)(now - s_started_at) >= s_timeout_ticks) {
      status = motor_only ? relays_open_motor() : relays_reset();

    } else if (s_state == SAFE_STATE_WAIT_MOTOR_SOLAR_OPEN) {
      StatusCode pos_status = relays_open_pos();
      StatusCode neg_status = relays_open_neg();

      status = pos_status == STATUS_CODE_OK ? neg_status : pos_status;

    } else {
      float current = (motor_only) ? s_storage->ws22_motor_can_storage->telemetry.bus_current : s_storage->pack_current;
      float threshold_a = (motor_only) ? SAFE_STATE_MOTOR_ONLY_CURRENT_THRESHOLD_A : SAFE_STATE_CURRENT_THRESHOLD_A;

      if (current > -threshold_a && current < threshold_a) {
        status = relays_open_motor();
        if (!motor_only) {
          StatusCode solar_status = relays_open_solar();
          if (status == STATUS_CODE_OK && solar_status == STATUS_CODE_OK) {
            next_state = SAFE_STATE_WAIT_MOTOR_SOLAR_OPEN;
          } else {
            status = relays_reset();
          }
        }
      } else {
        next_state = SAFE_STATE_WAIT_CURRENT;
      }
    }

    s_state = status == STATUS_CODE_OK ? next_state : SAFE_STATE_FAILED;
  }

  taskEXIT_CRITICAL();

  return status;
}

StatusCode safe_state_reset() {
  if (s_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  taskENTER_CRITICAL();

  StatusCode status = STATUS_CODE_INCOMPLETE;

  if (s_state == SAFE_STATE_IDLE || s_state == SAFE_STATE_COMPLETE) {
    s_state = SAFE_STATE_IDLE;
    status = STATUS_CODE_OK;
  }

  taskEXIT_CRITICAL();

  return status;
}
