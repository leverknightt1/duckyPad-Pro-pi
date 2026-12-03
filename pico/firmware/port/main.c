/* RP2350 entry point: start FreeRTOS (SMP, both cores) and run upstream app_main() as a task. */
#include <stdio.h>
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"

void app_main(void);

#define APP_MAIN_STACK_WORDS 4096

static void app_main_task(void *arg)
{
    (void)arg;
    app_main();
    vTaskDelete(NULL);
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    printf("stack overflow in %s\n", name);
    for (;;) tight_loop_contents();
}

void vApplicationMallocFailedHook(void)
{
    printf("malloc failed\n");
    for (;;) tight_loop_contents();
}

int main(void)
{
    stdio_init_all();
    xTaskCreate(app_main_task, "app_main", APP_MAIN_STACK_WORDS, NULL, tskIDLE_PRIORITY + 2, NULL);
    vTaskStartScheduler();
    for (;;) tight_loop_contents();
}
