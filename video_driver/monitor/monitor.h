#ifndef MONITOR_H
#define MONITOR_H

#include "../common/defs.h"

int monitor_init(void);
void monitor_deinit(void);
int monitor_register_chip(const chip_callback_t *chip);
int monitor_unregister_chip(u32 chip_id);
int monitor_check_chip(u32 chip_id, enum interface_type iface, diagnostic_result_t *result);
int monitor_register_error_handler(const error_handler_t *handler);
int monitor_handle_error(const error_status_t *status);

#endif /* MONITOR_H */