#include "uart.h"
#include "driver/uart.h"
#include "esp_log.h"
#include <string.h>

#define UART_PORT UART_NUM_0
#define UART_BAUD_RATE 115200
#define UART_RX_BUF_SIZE 1024
#define UART_TX_BUF_SIZE 1024
#define UART_MAX_INPUT_LENGTH 128
#define UART_EVENT_QUEUE_SIZE 32

typedef struct {
    char data[UART_MAX_INPUT_LENGTH];
    bool is_line; // true if this entry is a whole line (from LINEINPUT), false if single char/navigation
} uartEvent_t;

static data_mode_t current_mode = UART_MODE_NAVIGATION;

/* Event queue: circular buffer of strings */
static uartEvent_t event_queue[UART_EVENT_QUEUE_SIZE];
static int ev_head = 0;
static int ev_tail = 0;
static int ev_count = 0;

/* Aux buffer for building a line in LINEINPUT mode */
static char line_buf[UART_MAX_INPUT_LENGTH];
static int line_len = 0;
static uart_line_status_t pending_line_status = UART_LINE_NONE;

/* Low-level UART buffer used previously removed in favor of event queue */
void uart_init(void) {
    uart_config_t uart_config = {
        .baud_rate = UART_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 0
    };

    uart_param_config(UART_PORT, &uart_config);
    uart_driver_install(UART_PORT, UART_RX_BUF_SIZE, UART_TX_BUF_SIZE, 0, NULL, 0);
    uart_flush_input(UART_PORT);
}

void uart_set_mode(data_mode_t mode) {
    current_mode = mode;
}

/* Event queue helpers */
static void event_push(const char *s, bool is_line) {
    if (ev_count >= UART_EVENT_QUEUE_SIZE) return; // queue full: drop
    strncpy(event_queue[ev_head].data, s, UART_MAX_INPUT_LENGTH - 1);
    event_queue[ev_head].data[UART_MAX_INPUT_LENGTH - 1] = '\0';
    event_queue[ev_head].is_line = is_line;
    ev_head = (ev_head + 1) % UART_EVENT_QUEUE_SIZE;
    ev_count++;
}

static bool event_pop(char *out, int max_len, bool *out_is_line) {
    if (ev_count == 0) return false;
    if (max_len > 0) {
        strncpy(out, event_queue[ev_tail].data, max_len - 1);
        out[max_len - 1] = '\0';
    }
    if (out_is_line) *out_is_line = event_queue[ev_tail].is_line;
    ev_tail = (ev_tail + 1) % UART_EVENT_QUEUE_SIZE;
    ev_count--;
    return true;
}

/* Read raw bytes from UART and produce events */
void uart_update(void) {
    uint8_t byte;
    int length = 0;
    uart_get_buffered_data_len(UART_PORT, (size_t*)&length);
    while (length > 0) {
        int read = uart_read_bytes(UART_PORT, &byte, 1, 0);
        if (read <= 0) break;
        length -= read;
        char c = (char)byte;

        if (current_mode == UART_MODE_NAVIGATION) {
            // create a single-char string event
            char tmp[2] = { c, '\0' };
            event_push(tmp, false);
        } else { // UART_MODE_LINEINPUT
            if (c == 27) { // ESC cancela
                line_len = 0;
                pending_line_status = UART_LINE_CANCELLED;
            }
            else if (c == '\r' || c == '\n') { // Enter termina línea
                line_buf[line_len] = '\0';
                // push the assembled line as a line event (even if empty)
                event_push(line_buf, true);
                line_len = 0;
                pending_line_status = UART_LINE_NONE;
            }
            else {
                if (line_len < UART_MAX_INPUT_LENGTH - 1) {
                    line_buf[line_len++] = c;
                }
                // else descartar extra bytes
            }
        }
    }
}

/* New API: readChar returns first char of next event (or '\0' if none) */
char readChar(void) {
    char tmp[UART_MAX_INPUT_LENGTH];
    bool is_line = false;
    if (!event_pop(tmp, sizeof(tmp), &is_line)) return '\0';
    return tmp[0];
}

/* New API: readStringFromUart copies next event string into out_str.
   Returns UART_LINE_OK if a line/string was returned,
   UART_LINE_CANCELLED if a pending cancel occurred,
   UART_LINE_NONE if no event available. */
uart_line_status_t readStringFromUart(char *out_str, int max_len) {
    if (pending_line_status == UART_LINE_CANCELLED) {
        pending_line_status = UART_LINE_NONE;
        line_len = 0;
        return UART_LINE_CANCELLED;
    }

    char tmp[UART_MAX_INPUT_LENGTH];
    bool is_line = false;
    if (!event_pop(tmp, sizeof(tmp), &is_line)) return UART_LINE_NONE;

    // Copy popped string to caller buffer
    if (max_len > 0) {
        strncpy(out_str, tmp, max_len - 1);
        out_str[max_len - 1] = '\0';
    }

    // If the popped event was a line (from ENTER) report OK, otherwise
    // also report OK (caller can distinguish by length) — keep semantics simple.
    return UART_LINE_OK;
}

/* Legacy compatibility wrappers */
char uart_get_char(void) {
    return readChar();
}

uart_line_status_t uart_get_line(char *out_str, int max_len) {
    return readStringFromUart(out_str, max_len);
}