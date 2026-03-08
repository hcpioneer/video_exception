#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/list.h>
#include <linux/slab.h>
#include <linux/workqueue.h>

#include "monitor.h"

static const char *iface_names[] = {
    [INTERFACE_TYPEC] = "Type-C",
    [INTERFACE_DP] = "DP",
    [INTERFACE_HDMI] = "HDMI",
    [INTERFACE_MIPI] = "MIPI",
};

static const char *error_names[] = {
    [ERROR_NONE] = "None",
    [ERROR_POWER] = "Power",
    [ERROR_SIGNAL] = "Signal",
    [ERROR_I2C] = "I2C",
    // Type-C 特定错误
    [ERROR_TYPEC_LINK] = "Type-C Link",
    [ERROR_TYPEC_TIMING] = "Type-C Timing",
    [ERROR_TYPEC_PD] = "Type-C PD",
    // DP 特定错误
    [ERROR_DP_LINK] = "DP Link",
    [ERROR_DP_TIMING] = "DP Timing",
    [ERROR_DP_HPD] = "DP HPD",
    [ERROR_DP_EDID] = "DP EDID",
    // HDMI 特定错误
    [ERROR_HDMI_LINK] = "HDMI Link",
    [ERROR_HDMI_TIMING] = "HDMI Timing",
    [ERROR_HDMI_HPD] = "HDMI HPD",
    [ERROR_HDMI_EDID] = "HDMI EDID",
    // MIPI 特定错误
    [ERROR_MIPI_LINK] = "MIPI Link",
    [ERROR_MIPI_TIMING] = "MIPI Timing",
    [ERROR_MIPI_CLOCK] = "MIPI Clock",
};

// 芯片列表结构
typedef struct {
    struct list_head list;
    chip_callback_t chip;
    struct delayed_work diagnostic_work;
} chip_entry_t;

// 错误处理列表结构
typedef struct {
    struct list_head list;
    error_handler_t handler;
} error_handler_entry_t;

static LIST_HEAD(chip_list);
static LIST_HEAD(error_handler_list);

// 芯片特定的诊断工作队列处理函数
static void chip_diagnostic_work_handler(struct work_struct *work)
{
    chip_entry_t *entry = container_of(work, chip_entry_t, diagnostic_work.work);
    diagnostic_result_t result;
    enum interface_type iface;
    int interval;
    
    printk(KERN_INFO "Running diagnostic check for chip: %s (ID: %d)\n", 
           entry->chip.chip_name, entry->chip.chip_id);
    
    // 检查所有接口
    for (iface = 0; iface < INTERFACE_MAX; iface++) {
        monitor_check_chip(entry->chip.chip_id, iface, &result);
    }
    
    // 重新调度工作，使用芯片配置的轮询间隔
    interval = entry->chip.poll_interval > 0 ? entry->chip.poll_interval : 5; // 默认5秒
    schedule_delayed_work(&entry->diagnostic_work, interval * HZ);
}

int monitor_init(void)
{
    printk(KERN_INFO "Initializing monitor module...\n");
    // 初始化监控模块
    INIT_LIST_HEAD(&chip_list);
    INIT_LIST_HEAD(&error_handler_list);
    return 0;
}

void monitor_deinit(void)
{
    struct list_head *pos, *n;
    chip_entry_t *chip_entry;
    error_handler_entry_t *handler_entry;
    
    printk(KERN_INFO "Deinitializing monitor module...\n");
    
    // 清理芯片列表
    list_for_each_safe(pos, n, &chip_list) {
        chip_entry = list_entry(pos, chip_entry_t, list);
        // 取消工作队列
        cancel_delayed_work_sync(&chip_entry->diagnostic_work);
        list_del(pos);
        kfree(chip_entry);
    }
    
    // 清理错误处理列表
    list_for_each_safe(pos, n, &error_handler_list) {
        handler_entry = list_entry(pos, error_handler_entry_t, list);
        list_del(pos);
        kfree(handler_entry);
    }
}

int monitor_register_chip(const chip_callback_t *chip)
{
    chip_entry_t *entry;
    struct list_head *pos;
    chip_entry_t *existing;
    diagnostic_result_t result;
    enum interface_type iface;
    
    // 检查是否已注册
    list_for_each(pos, &chip_list) {
        existing = list_entry(pos, chip_entry_t, list);
        if (existing->chip.chip_id == chip->chip_id) {
            printk(KERN_ERR "Chip with ID %d already registered\n", chip->chip_id);
            return -EEXIST;
        }
    }
    
    // 分配内存并添加到列表
    entry = kzalloc(sizeof(*entry), GFP_KERNEL);
    if (!entry) {
        return -ENOMEM;
    }
    
    entry->chip = *chip;
    
    // 初始化芯片的工作队列
    INIT_DELAYED_WORK(&entry->diagnostic_work, chip_diagnostic_work_handler);
    
    list_add_tail(&entry->list, &chip_list);
    
    // 执行初始化检测
    printk(KERN_INFO "Performing initial diagnostic check for chip: %s (ID: %d)\n", 
           chip->chip_name, chip->chip_id);
    
    for (iface = 0; iface < INTERFACE_MAX; iface++) {
        monitor_check_chip(chip->chip_id, iface, &result);
    }
    
    // 启动工作队列，使用芯片配置的轮询间隔
    int interval = chip->poll_interval > 0 ? chip->poll_interval : 5; // 默认5秒
    printk(KERN_INFO "Starting diagnostic work queue for chip: %s (ID: %d) with interval %d seconds\n", 
           chip->chip_name, chip->chip_id, interval);
    
    schedule_delayed_work(&entry->diagnostic_work, interval * HZ);
    
    printk(KERN_INFO "Registered chip: %s (ID: %d)\n", chip->chip_name, chip->chip_id);
    return 0;
}

int monitor_unregister_chip(u32 chip_id)
{
    struct list_head *pos, *n;
    chip_entry_t *entry;
    
    list_for_each_safe(pos, n, &chip_list) {
        entry = list_entry(pos, chip_entry_t, list);
        if (entry->chip.chip_id == chip_id) {
            // 取消工作队列
            cancel_delayed_work_sync(&entry->diagnostic_work);
            list_del(pos);
            kfree(entry);
            printk(KERN_INFO "Unregistered chip: ID %d\n", chip_id);
            return 0;
        }
    }
    
    printk(KERN_ERR "Chip with ID %d not found\n", chip_id);
    return -ENOENT;
}

int monitor_register_error_handler(const error_handler_t *handler)
{
    error_handler_entry_t *entry;
    struct list_head *pos;
    error_handler_entry_t *existing;
    
    // 检查是否已注册
    list_for_each(pos, &error_handler_list) {
        existing = list_entry(pos, error_handler_entry_t, list);
        if (existing->handler.error == handler->error) {
            printk(KERN_ERR "Error handler for error type %d already registered\n", handler->error);
            return -EEXIST;
        }
    }
    
    // 分配内存并添加到列表
    entry = kzalloc(sizeof(*entry), GFP_KERNEL);
    if (!entry) {
        return -ENOMEM;
    }
    
    entry->handler = *handler;
    list_add_tail(&entry->list, &error_handler_list);
    
    printk(KERN_INFO "Registered error handler for error type %d\n", handler->error);
    return 0;
}

chip_entry_t *find_chip_by_id(u32 chip_id)
{
    struct list_head *pos;
    chip_entry_t *entry;
    
    list_for_each(pos, &chip_list) {
        entry = list_entry(pos, chip_entry_t, list);
        if (entry->chip.chip_id == chip_id) {
            return entry;
        }
    }
    
    return NULL;
}

error_handler_entry_t *find_error_handler(enum error_type error)
{
    struct list_head *pos;
    error_handler_entry_t *entry;
    
    list_for_each(pos, &error_handler_list) {
        entry = list_entry(pos, error_handler_entry_t, list);
        if (entry->handler.error == error) {
            return entry;
        }
    }
    
    return NULL;
}

void monitor_print_error(const error_status_t *status)
{
    if (status->error == ERROR_NONE) {
        printk(KERN_INFO "%s %s: No error\n", 
               status->chip_name, iface_names[status->iface]);
        return;
    }
    
    printk(KERN_ERR "%s %s: Error %s (code %d): %s\n",
           status->chip_name,
           iface_names[status->iface],
           error_names[status->error],
           status->error_code,
           status->error_msg);
}

int monitor_check_chip(u32 chip_id, enum interface_type iface, diagnostic_result_t *result)
{
    chip_entry_t *chip_entry;
    int ret;
    error_status_t status;
    error_handler_entry_t *handler_entry;
    
    result->has_error = 0;
    
    // 查找芯片
    chip_entry = find_chip_by_id(chip_id);
    if (!chip_entry) {
        printk(KERN_ERR "Chip with ID %d not found\n", chip_id);
        return -ENOENT;
    }
    
    // 调用芯片的状态检查回调
    if (chip_entry->chip.check_status) {
        ret = chip_entry->chip.check_status(iface, &status);
        if (ret) {
            result->has_error = 1;
            result->status = status;
            
            // 查找对应的错误处理回调
            handler_entry = find_error_handler(status.error);
            if (handler_entry && handler_entry->handler.print_error) {
                // 使用注册的错误打印回调
                handler_entry->handler.print_error(&status);
            } else {
                // 使用默认的错误打印
                monitor_print_error(&status);
            }
            
            // 处理错误
            monitor_handle_error(&status);
        }
    } else {
        printk(KERN_ERR "Chip %s has no check_status callback\n", chip_entry->chip.chip_name);
        return -EINVAL;
    }
    
    return ret;
}

int monitor_handle_error(const error_status_t *status)
{
    int ret = 0;
    error_handler_entry_t *handler_entry;
    chip_entry_t *chip_entry;
    
    printk(KERN_INFO "Handling error for %s %s...\n",
           status->chip_name,
           status->iface == INTERFACE_TYPEC ? "Type-C" :
           status->iface == INTERFACE_DP ? "DP" :
           status->iface == INTERFACE_HDMI ? "HDMI" : "MIPI");
    
    // 查找对应的错误处理回调
    handler_entry = find_error_handler(status->error);
    if (handler_entry && handler_entry->handler.recover) {
        // 使用注册的错误恢复回调
        ret = handler_entry->handler.recover(status);
    } else {
        // 查找芯片
        chip_entry = find_chip_by_id(status->chip_id);
        if (!chip_entry) {
            printk(KERN_ERR "Chip with ID %d not found\n", status->chip_id);
            return -ENOENT;
        }
        
        // 根据错误类型执行默认的恢复操作
        switch (status->error) {
        case ERROR_POWER:
            // 电源错误，执行电源循环
            if (chip_entry->chip.power_cycle) {
                ret = chip_entry->chip.power_cycle();
            } else {
                printk(KERN_ERR "Chip %s has no power_cycle callback\n", chip_entry->chip.chip_name);
                ret = -EINVAL;
            }
            break;
        case ERROR_SIGNAL:
            // 信号错误，执行重新初始化
            if (chip_entry->chip.reinit) {
                ret = chip_entry->chip.reinit();
            } else {
                printk(KERN_ERR "Chip %s has no reinit callback\n", chip_entry->chip.chip_name);
                ret = -EINVAL;
            }
            break;
        case ERROR_I2C:
            // I2C错误，执行复位
            if (chip_entry->chip.reset) {
                ret = chip_entry->chip.reset();
            } else {
                printk(KERN_ERR "Chip %s has no reset callback\n", chip_entry->chip.chip_name);
                ret = -EINVAL;
            }
            break;
        // Type-C 特定错误
        case ERROR_TYPEC_LINK:
        case ERROR_TYPEC_TIMING:
        case ERROR_TYPEC_PD:
            // Type-C错误，执行重新连接
            if (chip_entry->chip.relink) {
                ret = chip_entry->chip.relink(status->iface);
                if (ret && chip_entry->chip.reset) {
                    // 如果重新连接失败，执行复位
                    ret = chip_entry->chip.reset();
                }
            } else {
                printk(KERN_ERR "Chip %s has no relink callback\n", chip_entry->chip.chip_name);
                ret = -EINVAL;
            }
            break;
        // DP 特定错误
        case ERROR_DP_LINK:
        case ERROR_DP_TIMING:
        case ERROR_DP_HPD:
        case ERROR_DP_EDID:
            // DP错误，执行重新连接
            if (chip_entry->chip.relink) {
                ret = chip_entry->chip.relink(status->iface);
                if (ret && chip_entry->chip.reinit) {
                    // 如果重新连接失败，执行重新初始化
                    ret = chip_entry->chip.reinit();
                }
            } else {
                printk(KERN_ERR "Chip %s has no relink callback\n", chip_entry->chip.chip_name);
                ret = -EINVAL;
            }
            break;
        // HDMI 特定错误
        case ERROR_HDMI_LINK:
        case ERROR_HDMI_TIMING:
        case ERROR_HDMI_HPD:
        case ERROR_HDMI_EDID:
            // HDMI错误，执行重新连接
            if (chip_entry->chip.relink) {
                ret = chip_entry->chip.relink(status->iface);
                if (ret && chip_entry->chip.reinit) {
                    // 如果重新连接失败，执行重新初始化
                    ret = chip_entry->chip.reinit();
                }
            } else {
                printk(KERN_ERR "Chip %s has no relink callback\n", chip_entry->chip.chip_name);
                ret = -EINVAL;
            }
            break;
        // MIPI 特定错误
        case ERROR_MIPI_LINK:
        case ERROR_MIPI_TIMING:
        case ERROR_MIPI_CLOCK:
            // MIPI错误，执行重新初始化
            if (chip_entry->chip.reinit) {
                ret = chip_entry->chip.reinit();
                if (ret && chip_entry->chip.reset) {
                    // 如果重新初始化失败，执行复位
                    ret = chip_entry->chip.reset();
                }
            } else {
                printk(KERN_ERR "Chip %s has no reinit callback\n", chip_entry->chip.chip_name);
                ret = -EINVAL;
            }
            break;
        default:
            printk(KERN_ERR "Unknown error type %d\n", status->error);
            ret = -EINVAL;
            break;
        }
    }
    
    if (!ret) {
        printk(KERN_INFO "Recovery successful\n");
    } else {
        printk(KERN_ERR "Recovery failed with code %d\n", ret);
    }
    
    return ret;
}