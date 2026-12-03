/************************************************************************************************
 * @file   main.c
 *
 * @brief  Main file for horn_driver
 *
 * @date   2026-10-12
 * @author Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "gpio.h"
#include "log.h"
#include "master_tasks.h"
#include "mcu.h"
#include "tasks.h"

/* Intra-component Headers */
#include "horn_driver.h"



// this should be here for a start up because when we do it in the other fcn it might/shouldn't read not? research more
TASK(horn_driver, TASK_STACK_2048) {
  horn_driver_init();
}

TASK(_s_stack_turn_on_task, TASK_STACK_2048) {
  while (1) {
    //turn_on();
  }
}


#ifdef MS_PLATFORM_X86
#include "mpxe.h"
int main(int argc, char *argv[]) {
  mpxe_init(argc, argv);
}
#else
int main() {
#endif
  mcu_init();
  tasks_init();
  log_init();

  //horn_driver_init();
  
  // tasks_init_task(horn_driver, TASK_PRIORITY(3), NULL);
  tasks_init_task(_s_stack_turn_on_task, TASK_PRIORITY(1), NULL);

  tasks_start();

  LOG_DEBUG("exiting main?");
  return 0;
}