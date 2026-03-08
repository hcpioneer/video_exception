#!/bin/bash

# 测试视频驱动异常诊断和恢复框架

echo "Testing video driver exception diagnostics and recovery framework..."

# 编译驱动模块
echo "Compiling video driver module..."
make
if [ $? -ne 0 ]; then
    echo "Failed to compile video driver module"
    exit 1
fi
echo "Video driver module compiled successfully"

# 加载驱动模块
echo "Loading video driver module..."
sudo insmod video_driver.ko
if [ $? -ne 0 ]; then
    echo "Failed to load video driver module"
    exit 1
fi
echo "Video driver module loaded successfully"

# 检查模块是否加载成功
echo "Checking module status..."
lsmod | grep video_driver

# 等待一段时间让诊断工作队列运行
echo "Waiting for diagnostic checks..."
sleep 10

# 查看驱动日志
echo "Checking driver logs..."
dmesg | tail -n 30

# 卸载驱动模块
echo "Unloading video driver module..."
sudo rmmod video_driver
if [ $? -ne 0 ]; then
    echo "Failed to unload video driver module"
    exit 1
fi
echo "Video driver module unloaded successfully"

# 查看卸载后的日志
echo "Checking final logs..."
dmesg | tail -n 20

# 清理编译产物
echo "Cleaning up..."
make clean

echo "Test completed"
