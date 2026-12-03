#ifndef __SENSOR_INIT_TASK_H__
#define __SENSOR_INIT_TASK_H__

#define SENSOR_INIT_REALTIME    (1 << 0)
#define SENSOR_INIT_POWER       (1 << 1)
#define SENSOR_INIT_IMU         (1 << 2)
#define SENSOR_INIT_AHT         (1 << 3)
#define SENSOR_INIT_BAROMETER   (1 << 4)
#define SENSOR_INIT_ECOMPASS    (1 << 5)
#define SENSOR_INIT_HR_Meter    (1 << 6)
#define SENSOR_INIT_EEPROM      (1 << 7)
#define SENSOR_INIT_TOUCH       (1 << 8)
#define SENSOR_INIT_LCD         (1 << 9)
#define SENSOR_INIT_BLE         (1 << 10)
#define SENSOR_INIT_ALL         (SENSOR_INIT_REALTIME | SENSOR_INIT_POWER \
                                | SENSOR_INIT_IMU | SENSOR_INIT_AHT \
                                | SENSOR_INIT_BAROMETER | SENSOR_INIT_ECOMPASS \
                                | SENSOR_INIT_HR_Meter | SENSOR_INIT_EEPROM \
                                | SENSOR_INIT_TOUCH | SENSOR_INIT_LCD \
                                | SENSOR_INIT_BLE)
void SensorInitTask(void *parameters);
#endif

