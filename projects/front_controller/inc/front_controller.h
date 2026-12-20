#pragma once

/************************************************************************************************
 * @file   front_controller.h
 *
 * @brief  Header file for front_controller
 *
 * @date   2025-07-19
 * @author Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdint.h>

/* Inter-component Headers */
#include "global_enums.h"
#include "persist.h"
#include "status.h"
#include "ws22_motor_can.h"

/* Intra-component Headers */

/**
 * @defgroup Front_Controller
 * @brief    Front Controller Board Firmware
 * @{
 */

/* Forward declarations */
struct PowerSenseStorage;
struct AccelPedalStorage;
struct Ws22MotorCanStorage;
struct Ws22MotorCanConfig;

#define IS_REAR_CONNECTED 1U

/** @brief  Front controller pedal set to 10% deadzone  */
#define FRONT_CONTROLLER_ACCEL_INPUT_DEADZONE 0.10f

/** @brief  Front controller accel pedal top deadzone */
#define FRONT_CONTROLLER_ACCEL_TOP_DEADZONE 0.03f

/** @brief  Front controller pedal output floor */
#define FRONT_CONTROLLER_ACCEL_REMAP_MIN 0.0f

/** @brief  Front controller pedal exponent for non-linear feel */
#define FRONT_CONTROLLER_ACCEL_CURVE_EXPONENT 1.5f

/** @brief  Front controller accel pedal alpha value for low-pass filtering */
#define FRONT_CONTROLLER_ACCEL_LPF_ALPHA 0.50f

/** @brief  Accel pedal press threshold above which cruise control is temporarily overridden by direct pedal control */
#define FRONT_CONTROLLER_ACCEL_CC_OVERRIDE_DEADZONE 0.10f

/** @brief  Front controller brake pedal alpha value for low-pass filtering */
#define FRONT_CONTROLLER_BRAKE_LPF_ALPHA 0.20f

/** @brief  Front controller brake pedal set to 15% deadzone  */
#define FRONT_CONTROLLER_BRAKE_INPUT_DEADZONE 0.15f

/** @brief Max velocity value used for ws22 motor controllers */
#define WS22_CONTROLLER_MAX_VELOCITY 12000

/** @brief Max speed of vehicle in KPH */
#define MAX_VEHICLE_SPEED_KPH 50

/** @brief Default values of calibration values for when calibration fails */
#define FRONT_CONTROLLER_ACCEL_PEDAL_UPPER_VALUE_AMPLIFIED_DEFAULT 1120
#define FRONT_CONTROLLER_ACCEL_PEDAL_LOWER_VALUE_AMPLIFIED_DEFAULT 286

#define FRONT_CONTROLLER_ACCEL_PEDAL_OPAMP_THRESHOLD_DEFAULT 535
#define FRONT_CONTROLLER_ACCEL_PEDAL_REVERSED_DEFAULT true

#define FRONT_CONTROLLER_BRAKE_PEDAL_UPPER_VALUE_DEFAULT 1230
#define FRONT_CONTROLLER_BRAKE_PEDAL_LOWER_VALUE_DEFAULT 960

/**
 * @brief   Front Controller configuration data
 */
typedef struct {
  float accel_input_deadzone;        /**< Deadzone for accelerator input [0.0 - 1.0] */
  float accel_input_top_deadzone;    /**< Top deadzone for accelerator input [0.0 - 1.0] */
  float accel_input_remap_min;       /**< Pedal input value mapped to zero torque (e.g. 0.2 to avoid dead torque zone) */
  float accel_input_curve_exponent;  /**< Exponent for non-linear pedal mapping (1.0 = linear, >1 = exponential) */
  float accel_low_pass_filter_alpha; /**< Alpha value for accel pedal low pass filter */
  float accel_cc_override_deadzone;  /**< Accel pedal press threshold [0.0 - 1.0] above which cruise control is temporarily overridden by direct pedal control */
  float brake_pedal_deadzone;        /**< Deadzone for brake pedal input [0.0 - 1.0]  */
  float brake_pedal_activation_zone; /**< Activation zone for brake pedal input [0.0 - 1.0]  */
  float brake_low_pass_filter_alpha; /**< Alpha value for brake pedal low pass filter */
} FrontControllerConfig;

/**
 * @brief   Front Controller brake states
 */
typedef enum {
  BRAKE_STATE_DISABLED = 0,
  BRAKE_STATE_BRAKING,
} BrakeState;

/**
 * @brief   Front Controller storage
 */
typedef struct {
  BrakeState brake_state; /**< Brake state - enabled, braking, or regen */

  uint32_t vehicle_speed_kph; /**< Current vehicle speed in km/h */

  float brake_percentage;
  float accel_percentage;                /**< Acceleration pedal percentage after OPD algorithm and filtering is applied as a value between 0.0 - 1.0 */
  VehicleDriveState current_drive_state; /**< Current drive state of vehicle, determined by motor_can.c */
  uint16_t drive_request_token;          /**< Rear tell me when to drive (zero if yes) */

  struct PowerManagerStorage *power_manager_storage;  /**< Power manager storage */
  struct AccelPedalStorage *accel_pedal_storage;      /**< Acceleration pedal storage */
  struct BrakePedalStorage *brake_pedal_storage;      /**< Brake pedal storage */
  struct Ws22MotorCanStorage *ws22_motor_can_storage; /**< Wavesculptor 22 motor CAN storage */
  struct OpdStorage *opd_storage;                     /**< OPD storage */

  FrontControllerConfig *config;             /**< Pointer to the front controller configuration data */
  Ws22MotorCanConfig *ws22_motor_can_config; /**< Wavesculptor 22 motor CAN config - flags to indicate whether CAN for certain fields is enabled */
  PersistStorage *persist_storage;
  PedalPersistData *pedal_persist_data;
} FrontControllerStorage;

/**
 * @brief   Initialize the front controller interface
 * @param   storage Pointer to the front controller storage
 * @param   config Pointer to the front controller config
 * @return  STATUS_CODE_OK if front controller initialization succeeded
 *          STATUS_CODE_INVALID_ARGS if one of the parameters are incorrect
 */
StatusCode front_controller_init(FrontControllerStorage *storage, FrontControllerConfig *config, Ws22MotorCanConfig *motor_can_config);
/** @} */
