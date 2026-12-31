#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>

#define LED_BLINK_MS 200

static const struct device *const uart_dev = DEVICE_DT_GET(DT_NODELABEL(uart0));
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static struct k_work reply_work;
static uint8_t reply_byte;

static void reply_work_handler(struct k_work *work) {
    ARG_UNUSED(work);
    uart_poll_out(uart_dev, reply_byte);
}

static void uart_rx_callback(const struct device *dev, void *user_data) {
    uint8_t byte;

    ARG_UNUSED(user_data);

    if (!uart_irq_update(dev)) {
        return;
    }

    while (uart_irq_rx_ready(dev)) {
        if (uart_poll_in(dev, &byte) < 0) {
            break;
        }

        if (byte == '1') {
            gpio_pin_set_dt(&led, 1);
            reply_byte = byte;
            k_work_submit(&reply_work);
        } else if (byte == '0') {
            gpio_pin_set_dt(&led, 0);
            reply_byte = byte;
            k_work_submit(&reply_work);
        }
    }
}

static int ink66_uart_led_init(void) {
    int err;

    if (!gpio_is_ready_dt(&led)) {
        return -ENODEV;
    }

    err = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    if (err < 0) {
        return err;
    }

    /* Power-on indication: on, off, on, off, then start waiting for UART. */
    for (int i = 0; i < 2; i++) {
        gpio_pin_set_dt(&led, 1);
        k_sleep(K_MSEC(LED_BLINK_MS));
        gpio_pin_set_dt(&led, 0);
        k_sleep(K_MSEC(LED_BLINK_MS));
    }

    k_work_init(&reply_work, reply_work_handler);

    if (!device_is_ready(uart_dev)) {
        return -ENODEV;
    }

    err = uart_irq_callback_user_data_set(uart_dev, uart_rx_callback, NULL);
    if (err < 0) {
        return err;
    }

    uart_irq_rx_enable(uart_dev);
    return 0;
}

SYS_INIT(ink66_uart_led_init, APPLICATION, 80);
