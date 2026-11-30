#pragma once

/************************************************************************************************
 * @file    safe_state.h
 *
 * @brief   safe_state
 *
 * @date    2026-11-28
 * @author  Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "rear_controller.h"
#include "status.h"

/* Intra-component Headers */

/**
 * @defgroup safe_state
 * @brief    safe_state Firmware
 * @{
 */

typedef enum {
  SAFE_STATE_IDLE,                  /**< No request made yet */
  SAFE_STATE_WAIT_CURRENT,          /**< Waiting for pack current to reach below   */
  SAFE_STATE_WAIT_MOTOR_SOLAR_OPEN, /**< Open pack relays */
  SAFE_STATE_COMPLETE,              /**< All relays have been opened */
  SAFE_STATE_FAILED                 /**< Unexpected sequence state encountered; all contactors opened */
} SafeState;

/**
 * @brief   Initialize shutdown sequencing and enter the idle state
 * @param   storage Pointer to rear controller storage
 * @return  STATUS_CODE_OK on success
 *          STATUS_CODE_INVALID_ARGS if invalid arguments
 */
StatusCode safe_state_init(RearControllerStorage *storage);

/**
 * @brief   Schedule safe state if current state is idle
 * @param   duration_ms Maximum wait in milliseconds
 * @return  STATUS_CODE_OK on success
 *          STATUS_CODE_UNINITIALIZED if safe_state_init() was not run
 */
StatusCode safe_state_schedule(uint32_t duration_ms);

/**
 * @brief   Run safe state algorithm
 * @note    Current sample freshness and physical contactor position are not checked.
 *          STATUS_CODE_OK does not indicate that shutdown is complete or verified.
 * @return  STATUS_CODE_OK on success
 */
StatusCode safe_state_run(void);

/**
 * @brief   Rearm a completed shutdown without operating relays or clearing faults.
 * @return  STATUS_CODE_OK if the completed sequence was returned to idle.
 *          STATUS_CODE_INCOMPLETE if the sequence has not completed.
 *          STATUS_CODE_UNINITIALIZED if safe_state_init() has not succeeded.
 */
StatusCode safe_state_reset(void);

/** @} */
