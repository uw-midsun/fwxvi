/***********************************************************************************************
 * @file    rear_controller_state_manager.c
 *
 * @brief   Rear Controller state machine manager source file
 *
 * @date    2025-09-14
 * @author  Midnight Sun Team #24 - MSXVI
 ***********************************************************************************************/

/* Standard library Headers */
#include <stdio.h>

/* Inter-component Headers */
#include "delay.h"
#include "log.h"
#include "tasks.h"

/* Intra-component Headers */
#include "bps_fault.h"
#include "global_enums.h"
#include "rear_controller_getters.h"
#include "rear_controller_safety_limits.h"
#include "rear_controller_setters.h"
#include "rear_controller_state_manager.h"
#include "relays.h"
#include "safe_state.h"
#include "status.h"

static RearControllerStorage *rear_controller_storage = NULL;
static RearControllerState s_current_state = REAR_CONTROLLER_STATE_IDLE;

static bool started = false;

#define IS_MOTOR_CONNECTED 1U
#define REAR_STATE_MANAGER_DEBUG 0U

#if (REAR_STATE_MANAGER_DEBUG == 1)
#define CONDITIONAL_LOG_DEBUG(...) LOG_DEBUG(__VA_ARGS__)
#else
#define CONDITIONAL_LOG_DEBUG(...) \
  do {                             \
  } while (0)
#endif

StatusCode rear_controller_state_manager_init(RearControllerStorage *storage) {
  if (storage == NULL) {
    return STATUS_CODE_INVALID_ARGS;
  }

  rear_controller_storage = storage;
  started = false;
  s_current_state = REAR_CONTROLLER_STATE_START;

  return STATUS_CODE_OK;
}

StatusCode rear_controller_state_manager_step(RearControllerEvent event) {
  if (rear_controller_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  if (event == REAR_CONTROLLER_EVENT_FAULT || event == REAR_CONTROLLER_EVENT_HARD_FAULT) {
    bool bps_disabled = bps_is_disabled();
    StatusCode status = STATUS_CODE_OK;

    taskENTER_CRITICAL();

    if ((s_current_state != REAR_CONTROLLER_STATE_FAULT) || (event == REAR_CONTROLLER_EVENT_HARD_FAULT)) {
      s_current_state = REAR_CONTROLLER_STATE_FAULT;
      set_rear_controller_status_drive_ready_token(0U);
      if (!bps_disabled) {
        status = safe_state_schedule(SAFE_STATE_MODE_OPEN_ALL, (event == REAR_CONTROLLER_EVENT_HARD_FAULT) ? 0u : SAFE_STATE_FAULT_OPEN_TIMEOUT_MS);
      }
    }

    taskEXIT_CRITICAL();

    return status;
  }

  switch (s_current_state) {
    case REAR_CONTROLLER_STATE_START:
    case REAR_CONTROLLER_STATE_IDLE:
      if (event == REAR_CONTROLLER_EVENT_DRIVE_REQUEST) {
        StatusCode status = STATUS_CODE_OK;

        taskENTER_CRITICAL();

        if ((s_current_state == REAR_CONTROLLER_STATE_IDLE || (s_current_state == REAR_CONTROLLER_STATE_START && started)) &&
            !rear_controller_storage->bps_fault_live && (IS_MOTOR_CONNECTED == 0U || rear_controller_storage->precharge_complete)) {
          status = safe_state_reset();
          if (status == STATUS_CODE_OK) {
            status = relays_close_motor();
          }
        }

        taskEXIT_CRITICAL();

        if (status != STATUS_CODE_OK) {
          return status;
        }

        delay_ms(REAR_CLOSE_RELAYS_DELAY_MS);

        taskENTER_CRITICAL();

        if (s_current_state == REAR_CONTROLLER_STATE_FAULT || rear_controller_storage->bps_fault_live) {
          status = STATUS_CODE_INCOMPLETE;
        } else {
          s_current_state = REAR_CONTROLLER_STATE_DRIVE;
        }

        taskEXIT_CRITICAL();

        if (status == STATUS_CODE_OK && rear_controller_storage->bps_fault_record.fault_code != 0U) {
          bps_fault_clear(true);
        }
        return status;
      }
      if (event == REAR_CONTROLLER_EVENT_NEUTRAL_REQUEST) {

        taskENTER_CRITICAL();

        if (s_current_state == REAR_CONTROLLER_STATE_START) {
          s_current_state = REAR_CONTROLLER_STATE_IDLE;
        }

        taskEXIT_CRITICAL();
      }
      break;

    case REAR_CONTROLLER_STATE_DRIVE:
      if (event == REAR_CONTROLLER_EVENT_NEUTRAL_REQUEST) {
        StatusCode status = STATUS_CODE_OK;

        taskENTER_CRITICAL();

        if (s_current_state == REAR_CONTROLLER_STATE_DRIVE) {
          if (rear_controller_storage->motor_relay_closed) {
            status = safe_state_schedule(SAFE_STATE_MODE_OPEN_MOTOR_ONLY, SAFE_STATE_NEUTRAL_OPEN_TIMEOUT_MS);
          }

          if (status == STATUS_CODE_OK) {
            s_current_state = REAR_CONTROLLER_STATE_IDLE;
            set_rear_controller_status_drive_ready_token(0U);
          }
        }

        taskEXIT_CRITICAL();

        return status;
      }
      break;

    case REAR_CONTROLLER_STATE_FAULT:
      if (event == REAR_CONTROLLER_EVENT_RESET) {
        StatusCode status = safe_state_reset();
        if (status != STATUS_CODE_OK) {
          return status;
        }

        /* Establish both pack contactors first, then connect solar last */
        status = relays_close_pos();
        if (status == STATUS_CODE_OK) {
          status = relays_close_neg();
        }
        if (status == STATUS_CODE_OK) {
          status = relays_close_solar();
        }
        if (status == STATUS_CODE_OK) {
          status = bps_fault_clear(false);
        }

        if (status == STATUS_CODE_OK) {
          s_current_state = REAR_CONTROLLER_STATE_IDLE;
        } else {
          CONDITIONAL_LOG_DEBUG("Reset was unsuccessful\n");
          safe_state_schedule(SAFE_STATE_MODE_OPEN_ALL, 0U);
          return status;
        }
      }
      break;

    default:
      return rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_FAULT);
  }

  return STATUS_CODE_OK;
}

RearControllerState rear_controller_state_manager_get_state(void) {
  return s_current_state;
}

StatusCode rear_controller_update_state_manager_medium_cycle() {
  CONDITIONAL_LOG_DEBUG("Current state: %d\r\n", s_current_state);
  if (s_current_state == REAR_CONTROLLER_STATE_START && started == false) {
    relays_close_pos();
    relays_close_neg();
    relays_close_solar();
    relays_enable_ws22_lv();
    started = true;
    return STATUS_CODE_OK;
  }

  /* BPS disabled from steering is a full manual reset: clear the latched + persisted fault and re-close relays */
  if (bps_is_disabled() && (rear_controller_storage->bps_fault_record.fault_code != 0U || s_current_state == REAR_CONTROLLER_STATE_FAULT)) {
    if (s_current_state == REAR_CONTROLLER_STATE_FAULT) {
      return rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_RESET);
    }
    return bps_fault_clear(true);
  }

  /* Only a fault triggered live this power cycle opens the relays. A fault restored from flash on boot
   * (bps_fault_live == false) is broadcast for the BPS light but must not open the relays. */
  if (rear_controller_storage->bps_fault_live && s_current_state != REAR_CONTROLLER_STATE_FAULT) {
    rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_FAULT);
    return STATUS_CODE_OK;
  }

  taskENTER_CRITICAL();

  uint8_t drive_state_from_front = get_drive_status_state_data_drive_state();
  uint16_t request_token = get_drive_status_drive_request_token();

  taskEXIT_CRITICAL();

  if (request_token != 0U) {
    if (s_current_state != REAR_CONTROLLER_STATE_DRIVE) {
      rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_DRIVE_REQUEST);
    }

    taskENTER_CRITICAL();

    if (s_current_state == REAR_CONTROLLER_STATE_DRIVE && !rear_controller_storage->bps_fault_live && rear_controller_storage->motor_relay_closed &&
        request_token == get_drive_status_drive_request_token()) {
      set_rear_controller_status_drive_ready_token(request_token);
    }

    taskEXIT_CRITICAL();

  } else if ((drive_state_from_front == VEHICLE_DRIVE_STATE_NEUTRAL || drive_state_from_front == VEHICLE_DRIVE_STATE_FAULT) && s_current_state != REAR_CONTROLLER_STATE_IDLE) {
    rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_NEUTRAL_REQUEST);
  }
  return STATUS_CODE_OK;
}
