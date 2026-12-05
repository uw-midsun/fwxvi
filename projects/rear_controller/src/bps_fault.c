/************************************************************************************************
 * @file    bps_fault.c
 *
 * @brief   BPS Fault source file
 *
 * @date    2025-09-17
 * @author  Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */
#include <string.h>

/* Inter-component Headers */
#include "persist.h"
#include "tasks.h"

/* Intra-component Headers */
#include "bps_fault.h"
#include "rear_controller.h"
#include "rear_controller_getters.h"
#include "rear_controller_setters.h"
#include "rear_controller_state_manager.h"

#define LAST_PAGE (NUM_FLASH_PAGES - 1)

static PersistStorage persist_storage;
static RearControllerStorage *rear_controller_storage = NULL;

static BpsFaultRecord s_committed_record;

bool bps_is_disabled(void) {
  static bool s_steering_ever_heard = false;
  if (get_received_steering()) {
    s_steering_ever_heard = true;
  }
  return s_steering_ever_heard && !get_steering_buttons_bps_enabled();
}

static void s_update_bps_fault_can_fields(void) {
  set_rear_controller_status_triggers_bps_fault(rear_controller_storage->bps_fault_record.fault_code);
  set_rear_controller_status_triggers_cell_at_fault(rear_controller_storage->bps_fault_cell);
  /* Live faults block drive; a fault restored from flash (live == false) only shows the BPS light */
  set_rear_controller_status_triggers_bps_fault_live(rear_controller_storage->bps_fault_live);
  set_bps_fault_info_extra_info(rear_controller_storage->bps_fault_record.extra_info.raw);
}

StatusCode bps_fault_init(RearControllerStorage *storage) {
  if (storage == NULL) {
    return STATUS_CODE_INVALID_ARGS;
  }

  rear_controller_storage = storage;
  rear_controller_storage->bps_fault_cell = 0U;

  // TODO: Uncomment this when ready to test BPS faults
  // status_ok_or_return(persist_init(&persist_storage, LAST_PAGE, &(rear_controller_storage->bps_fault_record), sizeof(rear_controller_storage->bps_fault_record), false));

  /* Flash now matches the loaded record; seed the shadow so bps_fault_commit() skips redundant writes */
  s_committed_record = rear_controller_storage->bps_fault_record;

  /* If a fault was latched before power-down, broadcast it on the first medium cycle so the
   * front controller blinks the BPS light on startup until drive state is entered */
  if (rear_controller_storage->bps_fault_record.fault_code != 0U) {
    s_update_bps_fault_can_fields();
  }

  return STATUS_CODE_OK;
}

StatusCode bps_fault_commit() {
  if (rear_controller_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  /* Always refresh the broadcast fields; only touch flash when the persisted record actually changed */
  s_update_bps_fault_can_fields();

  if (memcmp(&s_committed_record, &rear_controller_storage->bps_fault_record, sizeof(s_committed_record)) != 0) {
    persist_commit(&persist_storage);
    s_committed_record = rear_controller_storage->bps_fault_record;
  }

  return STATUS_CODE_OK;
}

StatusCode trigger_bps_fault(BpsFault fault) {
  BpsFaultData no_data = { .raw = 0U };
  return trigger_bps_fault_with_data(fault, 0U, no_data);
}

StatusCode trigger_bps_fault_with_cell(BpsFault fault, uint8_t cell_at_fault) {
  BpsFaultData no_data = { .raw = 0U };
  return trigger_bps_fault_with_data(fault, cell_at_fault, no_data);
}

StatusCode trigger_bps_fault_with_data(BpsFault fault, uint8_t cell_at_fault, BpsFaultData data) {
  if (rear_controller_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  if (fault >= NUM_BPS_FAULTS) {
    return STATUS_CODE_INVALID_ARGS;
  }

  /* BPS disabled from steering: fully ignore the fault (no latch, no broadcast, no relay open) */
  if (bps_is_disabled()) {
    return STATUS_CODE_OK;
  }

  taskENTER_CRITICAL();

  /* Latch the detail snapshot of the first (root) fault; do not overwrite while a fault is active */
  if (rear_controller_storage->bps_fault_record.fault_code == 0U) {
    rear_controller_storage->bps_fault_record.extra_info = data;
  }

  rear_controller_storage->bps_fault_record.fault_code |= ((uint32_t)1U << fault);
  if (cell_at_fault != 0U) {
    rear_controller_storage->bps_fault_cell = cell_at_fault;
  }

  /* Mark this as a live fault so the state manager opens the relays
   * A fault restored from flash on boot never sets this, so it broadcasts the BPS light without opening relays */
  rear_controller_storage->bps_fault_live = true;

  RearControllerEvent next_state = REAR_CONTROLLER_EVENT_FAULT;
  if (fault == BPS_FAULT_KILLSWITCH || (fault == BPS_FAULT_OVERCURRENT)) {
    next_state = REAR_CONTROLLER_EVENT_HARD_FAULT;
  }
  StatusCode status = rear_controller_state_manager_step(next_state);

  taskEXIT_CRITICAL();

  /* Update CAN fields and persist the latched fault to flash so it survives a power cycle */
  bps_fault_commit();
  return status;
}

StatusCode bps_fault_clear(bool only_restored) {
  if (rear_controller_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  taskENTER_CRITICAL();

  if (only_restored && rear_controller_storage->bps_fault_live) {
    
    taskEXIT_CRITICAL();
  
    return STATUS_CODE_INCOMPLETE;
  }
  rear_controller_storage->bps_fault_record.fault_code = 0U;
  rear_controller_storage->bps_fault_record.extra_info.raw = 0U;
  rear_controller_storage->bps_fault_cell = 0U;
  rear_controller_storage->bps_fault_live = false;

  taskEXIT_CRITICAL();

  /* Persist the cleared state so a stale fault is not re-broadcast on the next boot */
  bps_fault_commit();

  return STATUS_CODE_OK;
}
