/*
 * Key matrix, aux buttons, encoders and expansion UART for RP2350.
 * Based on upstream input_task.c. Differences:
 *  - the matrix is active-low (columns driven low, rows pulled up), see pinmap.md
 *  - the encoder push buttons and +/- are a sixth matrix row instead of GPIOs
 */
#include <string.h>
#include "driver/gpio.h"
#include "hardware/gpio.h"
#include "pico/time.h"
#include "board_pins.h"
#include "input_task.h"
#include "rotary_encoder.h"
#include "shared.h"
#include "esp_log.h"
#include "freertos/semphr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "keypress_task.h"

static const char *TAG = "INPUT";

#define EXPANSION_UART_PORT_NUM 1
#define EXPANSION_BUF_SIZE 256
uint8_t expansion_rx_buf[EXPANSION_BUF_SIZE];
uint8_t expansion_tx_buf[EXPANSION_BUF_SIZE];
#define EXPANSION_UART_BAUD_RATE 115200
#define EXPANSION_UART_TX_PIN 16
#define EXPANSION_UART_RX_PIN 15

void expansion_uart_init(void)
{
  uart_config_t uart_config = {
    .baud_rate = EXPANSION_UART_BAUD_RATE,
    .data_bits = UART_DATA_8_BITS,
    .parity    = UART_PARITY_DISABLE,
    .stop_bits = UART_STOP_BITS_1,
    .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
    .source_clk = UART_SCLK_DEFAULT,
  };

  int expansion_intr_alloc_flags = 0; //ESP_INTR_FLAG_IRAM

  ESP_ERROR_CHECK(uart_driver_install(EXPANSION_UART_PORT_NUM, EXPANSION_BUF_SIZE, 0, 0, NULL, expansion_intr_alloc_flags));
  ESP_ERROR_CHECK(uart_param_config(EXPANSION_UART_PORT_NUM, &uart_config));
  ESP_ERROR_CHECK(uart_set_pin(EXPANSION_UART_PORT_NUM, EXPANSION_UART_TX_PIN, EXPANSION_UART_RX_PIN, -1, -1));
}

#define DEFAULT_HALF_STEP_STATE 0  // tracking at half step resolution, suitable for smooth encoder to make it more sensitive
#define SWITCH_EVENT_QUEUE_SIZE 10

rotary_encoder_info_t upper_rc_info;
rotary_encoder_info_t lower_rc_info;
QueueHandle_t rotary_encoder_event_queue;
QueueHandle_t switch_event_queue;
SemaphoreHandle_t kbscan_mutex;

void set_re_halfstep(uint8_t is_upper, uint8_t enable_hs)
{
  rotary_encoder_info_t *this_re;
  if(is_upper)
    this_re = &upper_rc_info;
  else
    this_re = &lower_rc_info;
  
  rotary_encoder_enable_half_steps(this_re, enable_hs);
}

void my_rotary_encoder_init(void)
{
  // esp32-rotary-encoder requires that the GPIO ISR service is installed before calling rotary_encoder_register()

  // below is called in MAIN, no need to call twice
    // ESP_ERROR_CHECK(gpio_install_isr_service(0));

    // Initialise the rotary encoder device with the GPIOs for A and B signals
    memset(&upper_rc_info, 0, sizeof(rotary_encoder_info_t));
    ESP_ERROR_CHECK(rotary_encoder_init(&upper_rc_info, RE1_A, RE1_B, ROTARY_ENCODER_UPPER));
    ESP_ERROR_CHECK(rotary_encoder_enable_half_steps(&upper_rc_info, DEFAULT_HALF_STEP_STATE));

  memset(&lower_rc_info, 0, sizeof(rotary_encoder_info_t));
    ESP_ERROR_CHECK(rotary_encoder_init(&lower_rc_info, RE2_A, RE2_B, ROTARY_ENCODER_LOWER));
    ESP_ERROR_CHECK(rotary_encoder_enable_half_steps(&lower_rc_info, DEFAULT_HALF_STEP_STATE));

    rotary_encoder_event_queue = rotary_encoder_create_queue();
    ESP_ERROR_CHECK(rotary_encoder_set_queue(&upper_rc_info, rotary_encoder_event_queue));
  ESP_ERROR_CHECK(rotary_encoder_set_queue(&lower_rc_info, rotary_encoder_event_queue));
}

uint8_t this_sw_state[MAX_TOTAL_SW_COUNT];
uint8_t last_sw_state[MAX_TOTAL_SW_COUNT];
uint32_t last_press_ts[MAX_TOTAL_SW_COUNT];

uint8_t rowcol_to_index(uint8_t row, uint8_t col)
{
  if(row >= SW_MATRIX_NUM_ROWS || col >= SW_MATRIX_NUM_COLS)
    return 0;
  return row*SW_MATRIX_NUM_COLS + col;
}

static const uint8_t col_pins[DP_MATRIX_NUM_COLS] = { DP_COL0, DP_COL1, DP_COL2, DP_COL3 };
static const uint8_t row_pins[DP_MATRIX_NUM_ROWS] = { DP_ROW0, DP_ROW1, DP_ROW2, DP_ROW3, DP_ROW4, DP_ROW5 };
/* row 5 (aux buttons) column -> switch ID */
static const uint8_t aux_swid[DP_MATRIX_NUM_COLS] = { RE1_SW, RE2_SW, SW_PLUS, SW_MINUS };

static void select_col(int col)
{
  /* active-low: the selected column is driven low, the others high */
  uint32_t value = DP_COL_MASK;
  if(col >= 0)
    value &= ~(1u << col_pins[col]);
  gpio_put_masked(DP_COL_MASK, value);
}

void sw_scan(void)
{
  if(xSemaphoreTake(kbscan_mutex, pdMS_TO_TICKS(KBSCAN_MUTEX_TIMEOUT_MS)) == pdFALSE)
      return;

  for(int col = 0; col < DP_MATRIX_NUM_COLS; col++)
  {
    select_col(col);
    busy_wait_us(30); // let the row lines settle through the diodes
    uint32_t all = gpio_get_all();
    for(int row = 0; row < SW_MATRIX_NUM_ROWS; row++)
      this_sw_state[rowcol_to_index(row, col)] = (all & (1u << row_pins[row])) ? 0 : 1;
    this_sw_state[aux_swid[col]] = (all & (1u << row_pins[DP_AUX_ROW])) ? 0 : 1;
  }
  select_col(-1);

  xSemaphoreGive(kbscan_mutex);
}

#define TOP_TWO_BITS 0xc0
#define CMD_ASK_START_ID_BITMASK 0x00
#define CMD_ASSIGN_START_ID_BITMASK 0x40
#define CMD_SW_PRESSED_BITMASK 0x80
#define CMD_SW_RELEASED_BITMASK 0xc0
#define EXPANSION_START_ID 0
void parse_expansion_data(uint8_t exp_data)
{
  uint8_t cmd_type = exp_data & TOP_TWO_BITS;
  if(cmd_type == CMD_ASK_START_ID_BITMASK)
  {
    memset(expansion_tx_buf, 0, EXPANSION_BUF_SIZE);
    expansion_tx_buf[0] = EXPANSION_START_ID | CMD_ASSIGN_START_ID_BITMASK;
    uart_write_bytes(EXPANSION_UART_PORT_NUM, expansion_tx_buf, 1);
  }
  else if(cmd_type == CMD_SW_PRESSED_BITMASK)
  {
    uint8_t swid = exp_data & 0x3f;
    switch_event_t sw_event = 
    {
      .id = swid + EXP_BUTTON_START,
      .type = SW_EVENT_SHORT_PRESS,
    };
    xQueueSend(switch_event_queue, &sw_event, NULL);
    this_sw_state[sw_event.id] = 1;
  }
  else if(cmd_type == CMD_SW_RELEASED_BITMASK)
  {
    uint8_t swid = exp_data & 0x3f;
    switch_event_t sw_event = 
    {
      .id = swid + EXP_BUTTON_START,
      .type = SW_EVENT_RELEASE,
    };
    xQueueSend(switch_event_queue, &sw_event, NULL);
    this_sw_state[sw_event.id] = 0;
  }
  // printf("got data: %x\n", exp_data);
}

void kb_scan_task(void *dummy)
{
  // set up initial state so it won't fire if a key is held on power-on
  sw_scan();
  memcpy(last_sw_state, this_sw_state, MAX_TOTAL_SW_COUNT);
  while(1)
  {
    delay_ms(INPUT_TASK_FREQ_MS);
    sw_scan();

    for (uint8_t i = 0; i < TOTAL_OBSW_COUNT; i++)
    {
      if(this_sw_state[i] == 1 && last_sw_state[i] == 0)
      {
        switch_event_t sw_event = 
        {
          .id = i,
          .type = SW_EVENT_SHORT_PRESS,
        };
        last_press_ts[i] = millis();
        xQueueSend(switch_event_queue, &sw_event, NULL);
      }
      else if(this_sw_state[i] == 0 && last_sw_state[i] == 1)
      {
        switch_event_t sw_event = 
        {
          .id = i,
          .type = SW_EVENT_RELEASE,
        };
        xQueueSend(switch_event_queue, &sw_event, NULL);
      }
      else if(this_sw_state[i] == 1 && last_press_ts[i] != MY_UINT32_MAX && millis() - last_press_ts[i] > 500)
      {
        switch_event_t sw_event = 
        {
          .id = i,
          .type = SW_EVENT_LONG_PRESS,
        };
        last_press_ts[i] = MY_UINT32_MAX;
        xQueueSend(switch_event_queue, &sw_event, NULL);
      }
    }
    
    //-------expansion parsing--------
    memset(expansion_rx_buf, 0, EXPANSION_BUF_SIZE);
    if(uart_read_bytes(EXPANSION_UART_PORT_NUM, expansion_rx_buf, 1, pdMS_TO_TICKS(10)))
      parse_expansion_data(expansion_rx_buf[0]);
    // --------------
    memcpy(last_sw_state, this_sw_state, MAX_TOTAL_SW_COUNT);
  }
}

void sd_card_det_isr(void* args)
{
  esp_restart();
}

void switch_init(void)
{
  for(int i = 0; i < DP_MATRIX_NUM_COLS; i++)
  {
    gpio_init(col_pins[i]);
    gpio_set_dir(col_pins[i], GPIO_OUT);
  }
  select_col(-1);

  for(int i = 0; i < DP_MATRIX_NUM_ROWS; i++)
  {
    gpio_init(row_pins[i]);
    gpio_set_dir(row_pins[i], GPIO_IN);
    gpio_pull_up(row_pins[i]);
  }

  const gpio_config_t sd_det_config = {
      .pin_bit_mask = BIT64(SD_CARD_DETECT_GPIO),
      .mode = GPIO_MODE_INPUT,
      .intr_type = GPIO_INTR_ANYEDGE,
      .pull_up_en = true,
      .pull_down_en = false,
  };
  ESP_ERROR_CHECK(gpio_config(&sd_det_config));
  gpio_isr_handler_add(SD_CARD_DETECT_GPIO, sd_card_det_isr, NULL);
  switch_event_queue = xQueueCreate(SWITCH_EVENT_QUEUE_SIZE, sizeof(switch_event_t));
  kbscan_mutex = xSemaphoreCreateMutex();
}

uint8_t poll_sw_state(uint8_t swid_zero_indexed, uint8_t perform_new_scan)
{
  if(swid_zero_indexed >= MAX_TOTAL_SW_COUNT)
    return 0;
  if(perform_new_scan)
    sw_scan();
  
  if(swid_zero_indexed == RE1_CW)
    return millis() - re_last_event_ts[0] < ROTARY_ENCODER_PERSISTENCE_MS && re_last_event_dir[0] == ROTARY_ENCODER_DIRECTION_CLOCKWISE;
  if(swid_zero_indexed == RE1_CCW)
    return millis() - re_last_event_ts[0] < ROTARY_ENCODER_PERSISTENCE_MS && re_last_event_dir[0] == ROTARY_ENCODER_DIRECTION_COUNTER_CLOCKWISE;
  if(swid_zero_indexed == RE2_CW)
    return millis() - re_last_event_ts[1] < ROTARY_ENCODER_PERSISTENCE_MS && re_last_event_dir[1] == ROTARY_ENCODER_DIRECTION_CLOCKWISE;
  if(swid_zero_indexed == RE2_CCW)
    return millis() - re_last_event_ts[1] < ROTARY_ENCODER_PERSISTENCE_MS && re_last_event_dir[1] == ROTARY_ENCODER_DIRECTION_COUNTER_CLOCKWISE;

  return this_sw_state[swid_zero_indexed];
}

void clear_sw_re_queue(void)
{
  xQueueReset(switch_event_queue);
  xQueueReset(rotary_encoder_event_queue);
}

uint8_t sw_queue_has_keydown_event(void)
{
  switch_event_t sw_event = { 0 };
  if(xQueueReceive(switch_event_queue, &sw_event, 0) == pdFALSE)
    return 0;
  if(sw_event.type == SW_EVENT_SHORT_PRESS)
    return 1;
  return 0;
}

uint8_t re_event_to_swid(rotary_encoder_event_t* re_event)
{
  if(re_event->state.id == 0 && re_event->state.direction == ROTARY_ENCODER_DIRECTION_CLOCKWISE)
    return RE1_CW;
  else if(re_event->state.id == 0 && re_event->state.direction == ROTARY_ENCODER_DIRECTION_COUNTER_CLOCKWISE)
    return RE1_CCW;
  else if(re_event->state.id == 1 && re_event->state.direction == ROTARY_ENCODER_DIRECTION_CLOCKWISE)
    return RE2_CW;
  else if(re_event->state.id == 1 && re_event->state.direction == ROTARY_ENCODER_DIRECTION_COUNTER_CLOCKWISE)
    return RE2_CCW;
  return 0;
}

uint32_t get_sw_state_bitfield(void)
{
  uint32_t bitfield = 0;
  uint8_t limit = (MAX_TOTAL_SW_COUNT < 32) ? MAX_TOTAL_SW_COUNT : 32;
  for(uint8_t i = 0; i < limit; i++)
    if(this_sw_state[i])
      bitfield |= (1UL << i);
  return bitfield;
}