/************************************************************************************************
 * @file    motor_can.c
 *
 * @brief   Motor Can
 *
 * @date    2025-11-25
 * @author  Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */
#include <math.h>

/* Inter-component Headers */
#include "ws22_motor_can.h"

/* Intra-component Headers */
#include "accel_pedal.h"
#include "front_controller_getters.h"
#include "front_controller_setters.h"
#include "motor_can.h"
#include "regen_brake.h"

#define MOTOR_CAN_DEBUG 0U

#if (MOTOR_CAN_DEBUG == 1)
#define CONDITIONAL_LOG_DEBUG(...) LOG_DEBUG(__VA_ARGS__)
#else
#define CONDITIONAL_LOG_DEBUG(...) \
  do {                             \
  } while (0)
#endif

#define IS_BRAKE_CONNECTED 0U

static FrontControllerStorage *front_controller_storage = NULL;

static VehicleDriveState current_drive_state;

static float regen_strength;
static bool regen_direction;
static float s_current_cmd = 0.0f;
static float s_velocity_cmd = 0.0f;

static float s_slew_current(float current, float target, float dt) {
  float rate = (target > current) ? MOTOR_CAN_CURRENT_RISE_RATE_PER_S : MOTOR_CAN_CURRENT_FALL_RATE_PER_S;
  float max_step = rate * dt;
  float delta = target - current;

  if (delta > max_step) {
    current += max_step;
  } else if (delta < -max_step) {
    current -= max_step;
  } else {
    current = target;
  }

  return fminf(fmaxf(current, 0.0f), 1.0f);
}

static bool s_requires_zero_crossing(float current_vel, float target_vel) {
  if ((current_vel > 0.0f && target_vel < 0.0f) || (current_vel < 0.0f && target_vel > 0.0f)) {
    return true;
  }
  return current_vel != 0.0f && target_vel == 0.0f;
}

static StatusCode s_build_drive_command(Ws22MotorControlData *control_data, CanMessage *msg) {
  if (control_data == NULL || msg == NULL) {
    return STATUS_CODE_INVALID_ARGS;
  }

  msg->id.raw = WS22_CAN_ID_DRIVE_CMD;
  msg->extended = false;
  msg->dlc = 8U;

  /* Pack velocity as float */
  union {
    float f;
    uint8_t bytes[4];
  } velocity_union;
  velocity_union.f = control_data->velocity;
  msg->data_u8[0] = velocity_union.bytes[0];
  msg->data_u8[1] = velocity_union.bytes[1];
  msg->data_u8[2] = velocity_union.bytes[2];
  msg->data_u8[3] = velocity_union.bytes[3];

  /* Pack current as float */
  union {
    float f;
    uint8_t bytes[4];
  } current_union;
  current_union.f = control_data->current;

  msg->data_u8[4] = current_union.bytes[0];
  msg->data_u8[5] = current_union.bytes[1];
  msg->data_u8[6] = current_union.bytes[2];
  msg->data_u8[7] = current_union.bytes[3];

  return STATUS_CODE_OK;
}

StatusCode motor_can_transmit_drive_command(void) {
  if (front_controller_storage == NULL || front_controller_storage->ws22_motor_can_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  CanMessage msg;
  Ws22MotorControlData control = front_controller_storage->ws22_motor_can_storage->control;

#if (IS_REAR_CONNECTED != 0U)
  uint16_t token = front_controller_storage->drive_request_token;
  if (token == 0U || token != get_rear_controller_status_drive_ready_token() || !get_rear_controller_status_triggers_motor_relay_closed()) {
    s_current_cmd = 0.0f;
    s_velocity_cmd = 0.0f;
    control.current = 0.0f;
    control.velocity = 0.0f;
  }
#endif

  status_ok_or_return(s_build_drive_command(&control, &msg));
  return can_transmit(&msg);
}

StatusCode motor_can_transmit_reset_command(void) {
  CanMessage msg;

  msg.id.raw = WS22_CAN_ID_RESET;
  msg.extended = false;
  msg.dlc = 0U;

  return can_transmit(&msg);
}

StatusCode motor_can_update_target_current_velocity() {
  if (front_controller_storage == NULL) {
    return STATUS_CODE_UNINITIALIZED;
  }

  current_drive_state = front_controller_storage->current_drive_state;

  if (current_drive_state == VEHICLE_DRIVE_STATE_INVALID) {
    return STATUS_CODE_INVALID_ARGS;
  }

  float target_current = 0.0f;
  float target_velocity = 0.0f;

  switch (current_drive_state) {
    case VEHICLE_DRIVE_STATE_DRIVE:
      CONDITIONAL_LOG_DEBUG("DRIVE, Accel percentage: %ld\r\n", (int32_t)(front_controller_storage->accel_pedal_storage->accel_percentage * 100));
      target_current = front_controller_storage->accel_pedal_storage->accel_percentage;
      target_velocity = (float)((-1) * WS22_CONTROLLER_MAX_VELOCITY);
      break;
    case VEHICLE_DRIVE_STATE_REVERSE:
      CONDITIONAL_LOG_DEBUG("REVERSE Accel percentage: %ld\r\n", (int32_t)(front_controller_storage->accel_pedal_storage->accel_percentage * 100));
      target_current = front_controller_storage->accel_pedal_storage->accel_percentage;
      target_velocity = (float)WS22_CONTROLLER_MAX_VELOCITY;
      break;
    case VEHICLE_DRIVE_STATE_CRUISE: {
      int32_t cruise_control_target_velocity = (int32_t)get_steering_cruise_control_target_velocity();
      CONDITIONAL_LOG_DEBUG("CRUISE, CC TARGET VELOCITY: %ld\r\n", cruise_control_target_velocity);
      target_current = 1.0f;
      target_velocity = (float)cruise_control_target_velocity / VEHICLE_RPM_TO_KPH;
      break;
    }
    case VEHICLE_DRIVE_STATE_BRAKE:
      CONDITIONAL_LOG_DEBUG("Braking\r\n");
      target_current = 0.0f;
      target_velocity = 0.0f;
      break;
    case VEHICLE_DRIVE_STATE_REGEN:
      regen_brake_run(&regen_strength, &regen_direction);
      CONDITIONAL_LOG_DEBUG("REGEN STRENGTH: %ld\r\n", (int32_t)(regen_strength * 100));

      if (regen_strength <= 0.0f) {
        target_current = 0.0f;
        target_velocity = 0.0f;
      } else if (regen_direction) {
        target_current = regen_strength;
        target_velocity = (float)WS22_CONTROLLER_MAX_VELOCITY;
      } else {
        target_current = regen_strength;
        target_velocity = (float)((-1) * WS22_CONTROLLER_MAX_VELOCITY);
      }

      break;
    case VEHICLE_DRIVE_STATE_NEUTRAL:
      CONDITIONAL_LOG_DEBUG("Neutral\r\n");
      target_current = 0.0f;
      target_velocity = 0.0f;
      break;
    case VEHICLE_DRIVE_STATE_FAULT:
      s_current_cmd = 0.0f;
      s_velocity_cmd = 0.0f;
      ws22_motor_can_set_current(0.0f);
      ws22_motor_can_set_velocity(0.0f);
      return STATUS_CODE_OK;
    default:
      /* Invalid drive state */
      return STATUS_CODE_INTERNAL_ERROR;
  }

  target_current = fminf(fmaxf(target_current, 0.0f), 1.0f);
  target_velocity = fminf(fmaxf(target_velocity, (float)(-WS22_CONTROLLER_MAX_VELOCITY)), (float)WS22_CONTROLLER_MAX_VELOCITY);

  if (s_current_cmd > 0.0f && s_requires_zero_crossing(s_velocity_cmd, target_velocity)) {
    s_current_cmd = s_slew_current(s_current_cmd, 0.0f, MOTOR_CAN_UPDATE_DT_S);
    if (s_current_cmd == 0.0f) {
      s_velocity_cmd = target_velocity;
    }
  } else {
    s_velocity_cmd = target_velocity;
    s_current_cmd = s_slew_current(s_current_cmd, target_current, MOTOR_CAN_UPDATE_DT_S);
  }

  ws22_motor_can_set_current(s_current_cmd);
  ws22_motor_can_set_velocity(s_velocity_cmd);

  return STATUS_CODE_OK;
}

StatusCode motor_can_init(FrontControllerStorage *storage) {
  if (storage == NULL) {
    return STATUS_CODE_INVALID_ARGS;
  }

  front_controller_storage = storage;
  s_current_cmd = 0.0f;
  s_velocity_cmd = 0.0f;
  current_drive_state = VEHICLE_DRIVE_STATE_INVALID;

  return STATUS_CODE_OK;
}

StatusCode motor_can_get_current_state(VehicleDriveState *current_state) {
  *current_state = current_drive_state;
  return STATUS_CODE_OK;
}

StatusCode motor_can_process_rx(CanMessage *msg) {
  return ws22_motor_can_process_rx(msg->data_u8, msg->id.raw, msg->dlc);
}
