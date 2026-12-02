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
#include "log.h"
#include "tasks.h"

/* Intra-component Headers */
#include "bps_fault.h"
#include "global_enums.h"
#include "rear_controller_getters.h"
#include "rear_controller_safety_limits.h"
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

/**
 * @brief   Asynchronous event handler
 */
static void rear_controller_state_manager_enter_state(RearControllerState new_state) {
  s_current_state = new_state;

  switch (new_state) {
    case REAR_CONTROLLER_STATE_IDLE:
      break;

    case REAR_CONTROLLER_STATE_DRIVE:
      /* Re-entering drive clears any latched fault */
      if (rear_controller_storage->bps_fault_record.fault_code != 0U) {
        bps_fault_clear();
      }
#if (IS_MOTOR_CONNECTED == 1)
      if (rear_controller_storage->precharge_complete) {
        relays_close_motor();
      } else {
        rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_NEUTRAL_REQUEST);
      }
#else
      relays_close_motor();
#endif
      break;

    case REAR_CONTROLLER_STATE_FAULT:
      break;
    case REAR_CONTROLLER_STATE_START:
      relays_close_pos();
      relays_close_neg();
      relays_close_solar();
      relays_enable_ws22_lv();
      started = true;
      break;
  }
}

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
    bool hard_fault = (event == REAR_CONTROLLER_EVENT_HARD_FAULT);
    bool bps_disabled = bps_is_disabled();
    StatusCode status = STATUS_CODE_OK;

    taskENTER_CRITICAL();

    if ((s_current_state != REAR_CONTROLLER_STATE_FAULT) || hard_fault) {
      rear_controller_state_manager_enter_state(REAR_CONTROLLER_STATE_FAULT);
      if (!bps_disabled) {
        status = safe_state_schedule(SAFE_STATE_MODE_OPEN_ALL, (hard_fault) ? 0u : SAFE_STATE_FAULT_OPEN_TIMEOUT_MS);
      }
    }

    taskEXIT_CRITICAL();

    return status;
  }

  switch (s_current_state) {
    case REAR_CONTROLLER_STATE_IDLE:
      if (event == REAR_CONTROLLER_EVENT_DRIVE_REQUEST) {
        StatusCode status = safe_state_reset();
        if (status != STATUS_CODE_OK) {
          return status;
        }
        rear_controller_state_manager_enter_state(REAR_CONTROLLER_STATE_DRIVE);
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
            rear_controller_state_manager_enter_state(REAR_CONTROLLER_STATE_IDLE);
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
          status = bps_fault_clear();
        }

        if (status == STATUS_CODE_OK) {
          rear_controller_state_manager_enter_state(REAR_CONTROLLER_STATE_IDLE);
        } else {
          CONDITIONAL_LOG_DEBUG("Reset was unsuccessful\n");
          safe_state_schedule(SAFE_STATE_MODE_OPEN_ALL, 0U);
          return status;
        }
      }
      break;

    case REAR_CONTROLLER_STATE_START:
      if (event == REAR_CONTROLLER_EVENT_NEUTRAL_REQUEST) {
        rear_controller_state_manager_enter_state(REAR_CONTROLLER_STATE_IDLE);
      } else if (event == REAR_CONTROLLER_EVENT_DRIVE_REQUEST) {
        rear_controller_state_manager_enter_state(REAR_CONTROLLER_STATE_DRIVE);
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
    rear_controller_state_manager_enter_state(REAR_CONTROLLER_STATE_START);
    return STATUS_CODE_OK;
  }

  /* BPS disabled from steering is a full manual reset: clear the latched + persisted fault and re-close relays */
  if (bps_is_disabled() && (rear_controller_storage->bps_fault_record.fault_code != 0U || s_current_state == REAR_CONTROLLER_STATE_FAULT)) {
    if (s_current_state == REAR_CONTROLLER_STATE_FAULT) {
      return rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_RESET);
    }
    if (!rear_controller_storage->bps_fault_live) {
      return bps_fault_clear();
    }
    return STATUS_CODE_INCOMPLETE;
  }

  /* Only a fault triggered live this power cycle opens the relays. A fault restored from flash on boot
   * (bps_fault_live == false) is broadcast for the BPS light but must not open the relays. */
  if (rear_controller_storage->bps_fault_live && s_current_state != REAR_CONTROLLER_STATE_FAULT) {
    rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_FAULT);
    return STATUS_CODE_OK;
  }

  uint8_t drive_state_from_front = get_drive_status_state_data_drive_state();
  if (s_current_state != REAR_CONTROLLER_STATE_DRIVE && (drive_state_from_front == VEHICLE_DRIVE_STATE_DRIVE || drive_state_from_front == VEHICLE_DRIVE_STATE_CRUISE ||
                                                         drive_state_from_front == VEHICLE_DRIVE_STATE_REVERSE || drive_state_from_front == VEHICLE_DRIVE_STATE_REGEN)) {
#if (IS_MOTOR_CONNECTED == 1)
    if (rear_controller_storage->precharge_complete) {
      rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_DRIVE_REQUEST);
    }
#else
    rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_DRIVE_REQUEST);
#endif
  } else if ((drive_state_from_front == VEHICLE_DRIVE_STATE_NEUTRAL || drive_state_from_front == VEHICLE_DRIVE_STATE_FAULT) && s_current_state != REAR_CONTROLLER_STATE_IDLE) {
    rear_controller_state_manager_step(REAR_CONTROLLER_EVENT_NEUTRAL_REQUEST);
  }
  return STATUS_CODE_OK;
}
