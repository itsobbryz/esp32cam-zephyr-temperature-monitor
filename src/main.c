/* ESP32-CAM + BME280 + two LEDs + PCF8574 LCD, Zephyr 4.3.0
 * Green = normal; Red = >=30.0C until <=29.5C
 * LCD: common HD44780 16x2 with PCF8574 backpack (0x27 or 0x3F)
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/sensor.h>

#define HIGH_MILLI_C    27000
#define NORMAL_MILLI_C  26500

#define BME_NODE DT_NODELABEL(bme280)
#define I2C_NODE DT_NODELABEL(i2c0)
#define GREEN_NODE DT_ALIAS(green_led)
#define RED_NODE DT_ALIAS(red_led)

static const struct device *const bme = DEVICE_DT_GET(BME_NODE);
static const struct device *const i2c_bus = DEVICE_DT_GET(I2C_NODE);
static const struct gpio_dt_spec green = GPIO_DT_SPEC_GET(GREEN_NODE, gpios);
static const struct gpio_dt_spec red = GPIO_DT_SPEC_GET(RED_NODE, gpios);

/* Common PCF8574-to-HD44780 wiring: P0=RS, P2=EN, P3=BL, P4-P7=D4-D7 */
#define LCD_RS 0x01
#define LCD_EN 0x04
#define LCD_BL 0x08

static uint8_t lcd_address;
static bool lcd_ready;

static void leds_set(bool red_on, bool green_on)
{
    (void)gpio_pin_set_dt(&red, red_on ? 1 : 0);
    (void)gpio_pin_set_dt(&green, green_on ? 1 : 0);
}

static int lcd_nibble(uint8_t nibble, bool data_mode)
{
    uint8_t val = (uint8_t)((nibble & 0x0f) << 4);
    val |= LCD_BL | (data_mode ? LCD_RS : 0);
    uint8_t seq[3] = {val, (uint8_t)(val | LCD_EN), val};
    return i2c_write(i2c_bus, seq, sizeof(seq), lcd_address);
}

static int lcd_send(uint8_t value, bool data_mode)
{
    int rc = lcd_nibble(value >> 4, data_mode);
    if (rc != 0) {
        return rc;
    }
    rc = lcd_nibble(value & 0x0f, data_mode);
    k_busy_wait(50);
    return rc;
}

static int lcd_init(void)
{
    k_msleep(50);
    const uint8_t init[] = {0x03, 0x03, 0x03, 0x02};
    for (size_t i = 0; i < sizeof(init); i++) {
        int rc = lcd_nibble(init[i], false);
        if (rc != 0) {
            return rc;
        }
        k_msleep(i < 2 ? 5 : 1);
    }
    const uint8_t commands[] = {0x28, 0x0c, 0x06, 0x01};
    for (size_t i = 0; i < sizeof(commands); i++) {
        int rc = lcd_send(commands[i], false);
        if (rc != 0) {
            return rc;
        }
    }
    k_msleep(2);
    return 0;
}

static int lcd_print_line(int row, const char *message)
{
    if (row != 0 && row != 1) {
        return -EINVAL;
    }
    int rc = lcd_send(row == 0 ? 0x80 : 0xc0, false);
    if (rc != 0) {
        return rc;
    }
    char text[17];
    (void)snprintf(text, sizeof(text), "%-16.16s", message);
    for (int i = 0; i < 16; ++i) {
        rc = lcd_send((uint8_t)text[i], true);
        if (rc != 0) {
            return rc;
        }
    }
    return 0;
}

static bool find_and_init_lcd(void)
{
    const uint8_t addresses[] = {0x27, 0x3f};
    for (size_t i = 0; i < sizeof(addresses); i++) {
        uint8_t backlight = LCD_BL;
        int rc = i2c_write(i2c_bus, &backlight, 1, addresses[i]);
        if (rc == 0) {
            lcd_address = addresses[i];
            printk("LCD found at 0x%02x\n", lcd_address);
            if (lcd_init() == 0) {
                return true;
            }
            printk("LCD initialization failed at 0x%02x\n", lcd_address);
        }
    }
    printk("LCD not found at 0x27 or 0x3f; continuing without LCD\n");
    return false;
}

int main(void)
{
    printk("ESP32-CAM Zephyr temperature monitor starting\n");

    if (!device_is_ready(i2c_bus) || !device_is_ready(bme)) {
        printk("I2C bus or BME280 not ready. Check overlay/wiring.\n");
        return 0;
    }
    if (!gpio_is_ready_dt(&green) || !gpio_is_ready_dt(&red)) {
        printk("LED GPIO not ready\n");
        return 0;
    }
    if (gpio_pin_configure_dt(&green, GPIO_OUTPUT_INACTIVE) != 0 ||
        gpio_pin_configure_dt(&red, GPIO_OUTPUT_INACTIVE) != 0) {
        printk("Failed to configure LED pins\n");
        return 0;
    }

    printk("BME280 ready (I2C 0x76)\n");
    lcd_ready = find_and_init_lcd();
    if (lcd_ready) {
        (void)lcd_print_line(0, "ESP32-CAM ZEPHYR");
        (void)lcd_print_line(1, "Starting...");
        k_msleep(1200);
    }

    bool high = false;
    while (true) {
        struct sensor_value temperature;
        int rc = sensor_sample_fetch(bme);
        if (rc == 0) {
            rc = sensor_channel_get(bme, SENSOR_CHAN_AMBIENT_TEMP, &temperature);
        }
        if (rc != 0) {
            printk("BME280 read failed (%d)\n", rc);
            leds_set(false, false);
            if (lcd_ready) {
                (void)lcd_print_line(0, "SENSOR ERROR");
                (void)lcd_print_line(1, "Check BME280");
            }
            k_msleep(1000);
            continue;
        }

        int32_t milli_c = (int32_t)sensor_value_to_milli(&temperature);
        if (milli_c >= HIGH_MILLI_C) {
            high = true;
        } else if (milli_c <= NORMAL_MILLI_C) {
            high = false;
        }
        leds_set(high, !high);

        int32_t magnitude = milli_c < 0 ? -milli_c : milli_c;
        int32_t whole = magnitude / 1000;
        int32_t frac2 = (magnitude % 1000) / 10;
        const char *sign = milli_c < 0 ? "-" : "";

        printk("Temperature: %s%ld.%02ld C | %s | %s ON\n",
               sign, (long)whole, (long)frac2,
               high ? "HIGH" : "NORMAL", high ? "RED" : "GREEN");

        if (lcd_ready) {
            char line1[17];
            (void)snprintf(line1, sizeof(line1), "Temp: %s%ld.%02ld C",
                           sign, (long)whole, (long)frac2);
            rc = lcd_print_line(0, line1);
            if (rc == 0) {
                rc = lcd_print_line(1, high ? "STATUS: HIGH" : "STATUS: NORMAL");
            }
            if (rc != 0) {
                printk("LCD update failed (%d)\n", rc);
                lcd_ready = false;
            }
        }
        k_msleep(1000);
    }
    return 0;
}
