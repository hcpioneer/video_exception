#ifndef VIDEO_DRIVER_DEFS_H
#define VIDEO_DRIVER_DEFS_H

#include <linux/types.h>

// 技术接口类型
enum interface_type {
    INTERFACE_TYPEC,
    INTERFACE_DP,
    INTERFACE_HDMI,
    INTERFACE_MIPI,
    INTERFACE_MAX
};

// 异常类型 - 通用错误
enum error_type {
    ERROR_NONE,
    ERROR_POWER,
    ERROR_SIGNAL,
    ERROR_I2C,
    // Type-C 特定错误
    ERROR_TYPEC_LINK,
    ERROR_TYPEC_TIMING,
    ERROR_TYPEC_PD,
    // DP 特定错误
    ERROR_DP_LINK,
    ERROR_DP_TIMING,
    ERROR_DP_HPD,
    ERROR_DP_EDID,
    // HDMI 特定错误
    ERROR_HDMI_LINK,
    ERROR_HDMI_TIMING,
    ERROR_HDMI_HPD,
    ERROR_HDMI_EDID,
    // MIPI 特定错误
    ERROR_MIPI_LINK,
    ERROR_MIPI_TIMING,
    ERROR_MIPI_CLOCK,
    ERROR_MAX
};

// 恢复操作类型
enum recovery_op {
    RECOVERY_RESET,
    RECOVERY_REINIT,
    RECOVERY_RELINK,
    RECOVERY_POWER_CYCLE,
    RECOVERY_MAX
};

// 异常状态结构
typedef struct {
    u32 chip_id;
    const char *chip_name;
    enum interface_type iface;
    enum error_type error;
    int error_code;
    char error_msg[256];
} error_status_t;

// 诊断结果结构
typedef struct {
    int has_error;
    error_status_t status;
} diagnostic_result_t;

// 芯片回调结构
typedef struct {
    u32 chip_id;
    const char *chip_name;
    int poll_interval; // 轮询间隔，单位：秒
    int (*check_status)(enum interface_type iface, error_status_t *status);
    int (*reset)(void);
    int (*reinit)(void);
    int (*relink)(enum interface_type iface);
    int (*power_cycle)(void);
} chip_callback_t;

// 异常处理回调结构
typedef struct {
    enum error_type error;
    int (*print_error)(const error_status_t *status);
    int (*recover)(const error_status_t *status);
} error_handler_t;

#endif /* VIDEO_DRIVER_DEFS_H */