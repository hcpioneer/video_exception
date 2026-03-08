#ifndef EXAMPLE_CHIP_H
#define EXAMPLE_CHIP_H

#include "../common/defs.h"

#define EXAMPLE_CHIP_ID 0x1234

int example_chip_init(void);
void example_chip_deinit(void);
int example_chip_register(void);
int example_chip_unregister(void);
int example_chip_check_status(enum interface_type iface, error_status_t *status);
int example_chip_reset(void);
int example_chip_reinit(void);
int example_chip_relink(enum interface_type iface);
int example_chip_power_cycle(void);

#endif /* EXAMPLE_CHIP_H */