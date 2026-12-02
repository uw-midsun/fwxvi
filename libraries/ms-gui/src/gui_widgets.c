/************************************************************************************************
 * @file   gui_widgets.c
 *
 * @brief  Common high-level LVGL widget abstractions implementation
 *
 * @date   2026-03-10
 * @author Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */
#include <stdbool.h>
#include <stdio.h>

#include "status.h"

/* Inter-component Headers */
#include "global_enums.h"
#if defined(STM32L4P5xx) || defined(MS_PLATFORM_X86)
#include "lvgl.h"
#endif

/* Intra-component Headers */
#include "clut.h"
#include "display_defs.h"
#include "gui_widgets.h"

#if defined(STM32L4P5xx) || defined(MS_PLATFORM_X86)
#include "lvgl_screens.h"
#include "lvgl_widgets.h"

static BarWidget s_soc_bar;

static LabelWidget s_top_label;
static LabelWidget s_cells_stats_label;
static LabelWidget s_temps_stats_label;
static LabelWidget s_aux_energy_label;
static LabelWidget s_fault_label; // CW_ADDED separate label for faults, so they dont replace the readings

static bool s_widgets_initialized;

const char *gui_widgets_bps_fault_text(uint16_t fault, bool *is_cell_fault) {
  if (is_cell_fault == NULL) {
    return "BPS FAULT";
  }

  *is_cell_fault = false;

  if (fault & BPS_FAULT_OVERVOLTAGE_MASK) {
    *is_cell_fault = true;
    return "BPS OVERVOLTAGE";
  }
  if (fault & BPS_FAULT_UNBALANCE_MASK) {
    *is_cell_fault = true;
    return "BPS UNBALANCE";
  }
  if (fault & BPS_FAULT_OVERTEMP_AMBIENT_MASK) {
    return "BPS OVERTEMP AMBIENT";
  }
  if (fault & BPS_FAULT_COMMS_LOSS_AFE_MASK) {
    return "BPS COMMS LOSS AFE";
  }
  if (fault & BPS_FAULT_COMMS_LOSS_CURR_SENSE_MASK) {
    return "BPS COMMS LOSS CURR";
  }
  if (fault & BPS_FAULT_OVERTEMP_CELL_MASK) {
    *is_cell_fault = true;
    return "BPS OVERTEMP CELL";
  }
  if (fault & BPS_FAULT_OVERCURRENT_MASK) {
    return "BPS OVERCURRENT";
  }
  if (fault & BPS_FAULT_UNDERVOLTAGE_MASK) {
    *is_cell_fault = true;
    return "BPS UNDERVOLTAGE";
  }
  if (fault & BPS_FAULT_KILLSWITCH_MASK) {
    return "BPS KILLSWITCH";
  }
  if (fault & BPS_FAULT_RELAY_CLOSE_FAILED_MASK) {
    return "BPS RELAY FAILED";
  }


  if (fault & BPS_FAULT_DISCONNECTED_MASK) {
    return "BPS DISCONNECTED";
  }

  return "BPS FAULT";
}

static const char *s_get_ws22_flag_text(uint16_t flags) {
  if (flags & ERROR_FLAG_HARDWARE_OVERCURRENT_MASK) {
    return "W22 HARDWARE_OVERCURRENT";
  }
  if (flags & ERROR_FLAG_SOFTWARE_OVERCURRENT_MASK) {
    return "W22 SOFTWARE_OVERCURRENT";
  }
  if (flags & ERROR_FLAG_DC_BUS_OV_MASK) {
    return "W22 DC_BUS_OV";
  }
  if (flags & ERROR_FLAG_BAD_HALL_SEQUENCE_MASK) {
    return "W22 BAD_HALL_SEQUENCE";
  }
  if (flags & ERROR_FLAG_WATCHDOG_CAUSED_RESET_MASK) {
    return "W22 WATCHDOG_CAUSED_RESET";
  }
  if (flags & ERROR_FLAG_CFG_READ_ERROR_MASK) {
    return "W22 CFG_READ_ERROR";
  }
  if (flags & ERROR_FLAG_DESATURATION_FAULT_MASK) {
    return "W22 DESATURATION_FAULT";
  }
  if (flags & ERROR_FLAG_MOTOR_OVER_SPEED_MASK) {
    return "W22 MOTOR_OVER_SPEED";
  }
  if (flags & LIMIT_FLAG_OUTPUT_VOLTAGE_PWM_MASK) {
    return "W22 OUTPUT_VOLTAGE_PWM_LIMIT";
  }
  if (flags & LIMIT_FLAG_MOTOR_CURRENT_MASK) {
    return "W22 MOTOR_CURRENT";
  }
  if (flags & LIMIT_FLAG_VELOCITY_MASK) {
    return "W22 VELOCITY_LIMIT";
  }
  if (flags & LIMIT_FLAG_BUS_CURRENT_MASK) {
    return "W22 BUS_CURRENT_LIMIT";
  }
  if (flags & LIMIT_FLAG_BUS_VOLTAGE_UPPER_MASK) {
    return "W22 BUS_VOLTAGE_UPPER_LIMIT";
  }
  if (flags & LIMIT_FLAG_BUS_VOLTAGE_LOWER_MASK) {
    return "W22 BUS_VOLTAGE_LOWER_LIMIT";
  }
  if (flags & LIMIT_FLAG_TEMPERATURE_MASK) {
    return "W22 TEMPERATURE_LIMIT";
  }

  return "WS22 FLAG";
}

static StatusCode s_create_soc_bar(GuiScreen *screen) {
  const BarWidgetConfig s_soc_bar_config = {
    .size = { .width = 80, .height = 20 },
    .position = {
      .type = WIDGET_POSITION_ALIGN,
      .value.align = { .align = WIDGET_ALIGN_IN_TOP_RIGHT, .x_offset = -30, .y_offset = 60 },
    },
    .label_text = "SOC",
    .label_alignment = WIDGET_ALIGN_OUT_TOP_LEFT,
    .orientation = WIDGET_ORIENTATION_HORIZONTAL,
    .indicator_color_id = GUI_COLOR_SOC_FILL,
  };

  return lvgl_widgets_create_bar(&s_soc_bar, &s_soc_bar_config, screen);
}

static StatusCode s_create_top_label(GuiScreen *screen) {
  const LabelWidgetConfig top_label_config = {
    .size = { .width = 300, .height = 30 },
    .position = { .type = WIDGET_POSITION_ALIGN, .value.align = { .align = WIDGET_ALIGN_IN_TOP_MID, .x_offset = 0, .y_offset = 0 } },
    .label_text = "P: 0V, 0A | M: 0V, 0A | S: 0A",
    .alignment = WIDGET_TEXT_ALIGN_CENTER,
    .text_color_id = GUI_COLOR_TEXT_PRIMARY,
    .font = GUI_SMALL_TEXT,
    .background_enabled = false,
    .background_color_id = 0,
    .border_enabled = true,
    .border_color_id = GUI_COLOR_LABEL_BORDER,
    .border_width = 1,
  };

  return lvgl_widgets_create_label(&s_top_label, &top_label_config, screen);
}

static StatusCode s_create_cell_stats_label(GuiScreen *screen) {
  const LabelWidgetConfig cell_stats_label_config = {
    .size = { .width = 100, .height = 50 },
    .position = { .type = WIDGET_POSITION_ALIGN, .value.align = { .align = WIDGET_ALIGN_IN_TOP_RIGHT, .x_offset = -10, .y_offset = 150 } },
    .label_text = "Cells\n0.000 V\n0.000 V",
    .alignment = WIDGET_TEXT_ALIGN_LEFT,
    .text_color_id = GUI_COLOR_TEXT_PRIMARY,
    .font = GUI_SMALL_TEXT,
    .background_enabled = false,
    .background_color_id = 0,
    .border_enabled = false,
    .border_color_id = GUI_COLOR_LABEL_BORDER,
    .border_width = 0,
  };

  return lvgl_widgets_create_label(&s_cells_stats_label, &cell_stats_label_config, screen);
}

static StatusCode s_create_temps_stats_label(GuiScreen *screen) {
  const LabelWidgetConfig temps_stats_label_config = {
    .size = { .width = 100, .height = 50 },
    .position = { .type = WIDGET_POSITION_ALIGN, .value.align = { .align = WIDGET_ALIGN_IN_TOP_RIGHT, .x_offset = -10, .y_offset = 86 } },
    .label_text = "Temps\nMot: 0 C\nMax C: 0 C",
    .alignment = WIDGET_TEXT_ALIGN_LEFT,
    .text_color_id = GUI_COLOR_TEXT_PRIMARY,
    .font = GUI_SMALL_TEXT,
    .background_enabled = false,
    .background_color_id = 0,
    .border_enabled = false,
    .border_color_id = GUI_COLOR_LABEL_BORDER,
    .border_width = 0,
  };

  return lvgl_widgets_create_label(&s_temps_stats_label, &temps_stats_label_config, screen);
}

static StatusCode s_create_aux_energy_label(GuiScreen *screen) {
  const LabelWidgetConfig aux_energy_label_config = {
    .size = { .width = 100, .height = 32 },
    .position = { .type = WIDGET_POSITION_ALIGN, .value.align = { .align = WIDGET_ALIGN_IN_TOP_RIGHT, .x_offset = -10, .y_offset = 210 } },
    .label_text = "Aux: 0.00V\nNrg: 0 Wh",
    .alignment = WIDGET_TEXT_ALIGN_LEFT,
    .text_color_id = GUI_COLOR_TEXT_PRIMARY,
    .font = GUI_SMALL_TEXT,
    .background_enabled = false,
    .background_color_id = 0,
    .border_enabled = false,
    .border_color_id = GUI_COLOR_LABEL_BORDER,
    .border_width = 0,
  };

  return lvgl_widgets_create_label(&s_aux_energy_label, &aux_energy_label_config, screen);
}

/* CW_ADDED creates the fault label at the bottom middle of the screen.
   Empty when there is no fault, so you cant see it */
static StatusCode s_create_fault_label(GuiScreen *screen) {
  const LabelWidgetConfig fault_label_config = {
    .size = { .width = 260, .height = 28 },
    .position = { .type = WIDGET_POSITION_ALIGN, .value.align = { .align = WIDGET_ALIGN_IN_BOTTOM_MID, .x_offset = 0, .y_offset = -2 } },
    .label_text = "",
    .alignment = WIDGET_TEXT_ALIGN_CENTER,
    .text_color_id = GUI_COLOR_BPS_FAULT_TEXT,
    .font = GUI_SMALL_TEXT,
    .background_enabled = false,
    .background_color_id = 0,
    .border_enabled = false,
    .border_color_id = GUI_COLOR_LABEL_BORDER,
    .border_width = 0,
  };

  return lvgl_widgets_create_label(&s_fault_label, &fault_label_config, screen);
}

StatusCode gui_widgets_init_screen(GuiScreen *screen) {
  if (screen == NULL) {
    return STATUS_CODE_INVALID_ARGS;
  }

  if (s_widgets_initialized) {
    return STATUS_CODE_ALREADY_INITIALIZED;
  }

  status_ok_or_return(s_create_top_label(screen));
  status_ok_or_return(s_create_cell_stats_label(screen));
  status_ok_or_return(s_create_temps_stats_label(screen));
  status_ok_or_return(s_create_aux_energy_label(screen));
  status_ok_or_return(s_create_fault_label(screen)); // CW_ADDED build the fault label with other widgets
  status_ok_or_return(s_create_soc_bar(screen));

  s_widgets_initialized = true;

  return STATUS_CODE_OK;
}

void gui_widgets_deinit(void) {
  s_soc_bar = (BarWidget){ 0 };
  s_top_label = (LabelWidget){ 0 };
  s_cells_stats_label = (LabelWidget){ 0 };
  s_temps_stats_label = (LabelWidget){ 0 };
  s_aux_energy_label = (LabelWidget){ 0 };
  s_fault_label = (LabelWidget){ 0 }; // CW_ADDED clear label on deinit
  s_widgets_initialized = false;
}

StatusCode gui_widgets_init(void) {
  GuiScreen *screen = lvgl_get_active_screen();

  if (screen == NULL) {
    return STATUS_CODE_INTERNAL_ERROR;
  }

  return gui_widgets_init_screen(screen);
}

/* Format a signed float as "<sign><whole>.<1dp>" into buf. Currents are signed (regen/solar go
   negative), and the embedded printf is built without %f support, so decompose by hand and carry
   the sign explicitly to keep small negatives (e.g. -0.5) from dropping their sign. */
static void s_format_signed_1dp(char *buf, size_t len, float value) {
  const char *sign = (value < 0.0f) ? "-" : "";
  float magnitude = (value < 0.0f) ? -value : value;
  int whole = (int)magnitude;
  int frac = (int)((magnitude - (float)whole) * 10.0f + 0.5f);
  if (frac >= 10) {
    whole += 1;
    frac -= 10;
  }
  /* Clamp both fields to provably small ranges so neither %d can overflow the caller's fixed-size
   * buffer (also bounds a bogus out-of-range reading); magnitude is already non-negative. */
  if (whole < 0) {
    whole = 0;
  } else if (whole > 99999) {
    whole = 99999;
  }
  if (frac < 0) {
    frac = 0;
  } else if (frac > 9) {
    frac = 9;
  }
  snprintf(buf, len, "%s%d.%d", sign, whole, frac);
}

/* CW_MODIFIED before, a fault replaced the voltage and current text in the top label
   Now the top label always shows the readings, and the fault has its own label */
StatusCode gui_widgets_set_top_label(float pack_voltage, float pack_current, float motor_bus_voltage, float motor_bus_current, uint16_t bps_fault, uint8_t cell_at_fault, uint16_t ws22_flags) {
  if (!s_widgets_initialized) {
    return STATUS_CODE_UNINITIALIZED;
  }
  // CW_MODIFIED readings are always built and shown, even when there is a fault
  char readings_buffer[LABEL_MAX_CHARS];
  /* Currents arrive as signed floats; format each with one decimal so regen/solar read correctly */
  char pack_current_str[12];
  char motor_current_str[12];
  char solar_current_str[12];
  s_format_signed_1dp(pack_current_str, sizeof(pack_current_str), pack_current);
  s_format_signed_1dp(motor_current_str, sizeof(motor_current_str), motor_bus_current);
  s_format_signed_1dp(solar_current_str, sizeof(solar_current_str), motor_bus_current - pack_current);
  snprintf(readings_buffer, sizeof(readings_buffer), "P: %uV, %sA | M: %uV, %sA | S: %sA", (unsigned)pack_voltage, pack_current_str, (unsigned)motor_bus_voltage, motor_current_str, solar_current_str);
  status_ok_or_return(lvgl_widgets_set_label_text(&s_top_label, readings_buffer));

  // CW_ADDED: the fault text goes in its own label, stays empty ("") when there is no fault
  char fault_buffer[LABEL_MAX_CHARS] = "";

  if (bps_fault) {
    bool is_cell_fault = false;
    const char *fault_text = gui_widgets_bps_fault_text(bps_fault, &is_cell_fault);

    if (is_cell_fault && cell_at_fault != 0U) {
      snprintf(fault_buffer, sizeof(fault_buffer), "%s, %u", fault_text, cell_at_fault);
    } else {
      snprintf(fault_buffer, sizeof(fault_buffer), "%s", fault_text);
    }
  } else if (ws22_flags) {
    snprintf(fault_buffer, sizeof(fault_buffer), "%s", s_get_ws22_flag_text(ws22_flags));
  }

  // CW_ADDED show the fault text (or clear it) in the fault label
  return lvgl_widgets_set_label_text(&s_fault_label, fault_buffer);
}

StatusCode gui_widgets_set_cell_stats_label(uint16_t min_cell_voltage_mv, uint16_t max_cell_voltage_mv) {
  if (!s_widgets_initialized) {
    return STATUS_CODE_UNINITIALIZED;
  }

  char text_buffer[LABEL_MAX_CHARS];
  snprintf(text_buffer, sizeof(text_buffer), "Cells\n%u.%03u V\n%u.%03u V", min_cell_voltage_mv / 10000U, (min_cell_voltage_mv % 10000U) / 10U, max_cell_voltage_mv / 10000U,
           (max_cell_voltage_mv % 10000U) / 10U);

  return lvgl_widgets_set_label_text(&s_cells_stats_label, text_buffer);
}

StatusCode gui_widgets_set_temps_stats_label(int16_t motor_temp_c, uint16_t max_cell_temp_c) {
  if (!s_widgets_initialized) {
    return STATUS_CODE_UNINITIALIZED;
  }

  char text_buffer[LABEL_MAX_CHARS];
  snprintf(text_buffer, sizeof(text_buffer), "Temps\nMot: %d C\nMax C: %u C", motor_temp_c, max_cell_temp_c);

  return lvgl_widgets_set_label_text(&s_temps_stats_label, text_buffer);
}

StatusCode gui_widgets_set_soc_bar(uint8_t soc_percent) {
  if (!s_widgets_initialized) {
    return STATUS_CODE_UNINITIALIZED;
  }

  return lvgl_widgets_set_bar_value(&s_soc_bar, soc_percent);
}

StatusCode gui_widgets_set_aux_energy_label(int16_t aux_mv, float energy_wh) {
  if (!s_widgets_initialized) {
    return STATUS_CODE_UNINITIALIZED;
  }

  int16_t aux_abs_mv = (aux_mv < 0) ? (int16_t)-aux_mv : aux_mv;
  char text_buffer[LABEL_MAX_CHARS];
  snprintf(text_buffer, sizeof(text_buffer), "Aux: %d.%02dV\nNrg: %d Wh", aux_mv / 1000, (aux_abs_mv % 1000) / 10, (int)energy_wh);

  return lvgl_widgets_set_label_text(&s_aux_energy_label, text_buffer);
}

#else
StatusCode gui_widgets_init(void) {
  return STATUS_CODE_OK;
}

StatusCode gui_widgets_init_screen(GuiScreen *screen) {
  (void)screen;
  return STATUS_CODE_OK;
}

void gui_widgets_deinit(void) {}

StatusCode gui_widgets_set_soc_bar(uint8_t soc_percent) {
  (void)soc_percent;
  return STATUS_CODE_OK;
}

StatusCode gui_widgets_set_top_label(float pack_voltage, float pack_current, float motor_bus_voltage, float motor_bus_current, uint16_t bps_fault, uint8_t cell_at_fault, uint16_t ws22_flags) {
  (void)pack_voltage;
  (void)pack_current;
  (void)motor_bus_voltage;
  (void)motor_bus_current;
  (void)bps_fault;
  (void)cell_at_fault;
  (void)ws22_flags;
  return STATUS_CODE_OK;
}

StatusCode gui_widgets_set_cell_stats_label(uint16_t min_cell_voltage_mv, uint16_t max_cell_voltage_mv) {
  (void)min_cell_voltage_mv;
  (void)max_cell_voltage_mv;
  return STATUS_CODE_OK;
}

StatusCode gui_widgets_set_temps_stats_label(int16_t motor_temp_c, uint16_t max_cell_temp_c) {
  (void)motor_temp_c;
  (void)max_cell_temp_c;
  return STATUS_CODE_OK;
}

StatusCode gui_widgets_set_aux_energy_label(int16_t aux_mv, float energy_wh) {
  (void)aux_mv;
  (void)energy_wh;
  return STATUS_CODE_OK;
}

#endif
