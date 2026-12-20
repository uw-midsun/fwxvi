/************************************************************************************************
 * @file   main.c
 *
 * @brief  Main file for front_controller
 *
 * @date   2025-07-19
 * @author Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "adc.h"
#include "can.h"
#include "gpio.h"
#include "log.h"
#include "master_tasks.h"
#include "mcu.h"
#include "persist.h"
#include "tasks.h"

/* Intra-component Headers */
#include "accel_pedal.h"
#include "brake_pedal.h"
#include "front_controller.h"
#include "front_controller_state_manager.h"
#include "motor_can.h"
#include "opd.h"
#include "pedal_calib_handler.h"
#include "power_manager.h"
#include "ws22_motor_can.h"

Ws22MotorCanStorage motor_can_storage = { 0 };

PedalPersistData pedal_persist_data = { 0 };
PersistStorage persist_storage = { 0 };

FrontControllerStorage front_controller_storage = {
  .ws22_motor_can_storage = &motor_can_storage,
  .persist_storage = &persist_storage,
  .pedal_persist_data = &pedal_persist_data,
};

FrontControllerConfig front_controller_config = {
  .accel_input_deadzone = FRONT_CONTROLLER_ACCEL_INPUT_DEADZONE,
  .accel_input_top_deadzone = FRONT_CONTROLLER_ACCEL_TOP_DEADZONE,
  .accel_input_remap_min = FRONT_CONTROLLER_ACCEL_REMAP_MIN,
  .accel_input_curve_exponent = FRONT_CONTROLLER_ACCEL_CURVE_EXPONENT,
  .accel_low_pass_filter_alpha = FRONT_CONTROLLER_ACCEL_LPF_ALPHA,
  .accel_cc_override_deadzone = FRONT_CONTROLLER_ACCEL_CC_OVERRIDE_DEADZONE,
  .brake_pedal_deadzone = FRONT_CONTROLLER_BRAKE_INPUT_DEADZONE,
  .brake_low_pass_filter_alpha = FRONT_CONTROLLER_BRAKE_LPF_ALPHA,
};

Ws22MotorCanConfig motor_can_config = {
  .ws22_status_info_enabled = true,
  .ws22_bus_measurement_enabled = true,
  .ws22_velocity_measurement_enabled = true,
  .ws22_phase_current_enabled = true,
  .ws22_motor_voltage_enabled = true,
  .ws22_motor_current_enabled = true,
  .ws22_motor_back_emf_enabled = true,
  .ws22_rail_15v_enabled = true,
  .ws22_temperature_enabled = true,
  .ws22_drive_cmd_enabled = false,
};

VehicleDriveState drive_state;

void pre_loop_init() {
  motor_can_transmit_reset_command();
}

void run_fast_cycle() {
  run_can_rx_all();
  adc_run();

  pedal_calib_handler_run(&front_controller_storage);

  accel_pedal_run();
  brake_pedal_run();
  opd_run();
  motor_can_update_target_current_velocity();

  motor_can_transmit_drive_command();
}

void run_medium_cycle() {
  front_controller_update_state_manager_medium_cycle();
  run_can_tx_medium();
}

void run_slow_cycle() {
  run_can_tx_slow();
  power_manager_run_current_sense();
}

#ifdef MS_PLATFORM_X86
#include "mpxe.h"
int main(int argc, char *argv[]) {
  mpxe_init(argc, argv);
#else
int main() {
#endif
  mcu_init();
  tasks_init();
  log_init();

  front_controller_init(&front_controller_storage, &front_controller_config, &motor_can_config);

  init_master_tasks();

  tasks_start();

  LOG_DEBUG("exiting main?");
  return 0;
}
