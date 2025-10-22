#include <Arduino.h>
#include "modulos/uart/uart.h"
#include <string.h>





void setup() {
    Serial.begin(115200);
    uart_init();
    uart_set_mode(UART_MODE_NAVIGATION);
    Serial.println("UART test: presiona '0' para alternar modo NAVIGATION <-> LINEINPUT");
}

void loop() {
    static data_mode_t current = UART_MODE_NAVIGATION;
    char buf[UART_MAX_INPUT_LENGTH];

    // Leer bytes y llenar la cola interna
    uart_update();

    if (current == UART_MODE_NAVIGATION) {
        // En modo navegación procesamos caracteres individuales
        char c = readChar();
        if (c == '\0') {
            delay(10);
            return;
        }

        if (c == '0') {
            // toggle
            current = (current == UART_MODE_NAVIGATION) ? UART_MODE_LINEINPUT : UART_MODE_NAVIGATION;
            uart_set_mode(current);
            if (current == UART_MODE_NAVIGATION) {
                Serial.println("Modo cambiado: NAVIGATION");
            } else {
                Serial.println("Modo cambiado: LINEINPUT");
            }
            return;
        }

        // Echo loopback del carácter
        Serial.write(c);
    } else {
        // En modo LINEINPUT procesamos líneas completas
        uart_line_status_t st = readStringFromUart(buf, sizeof(buf));
        if (st == UART_LINE_NONE) {
            delay(10);
            return;
        }
        if (st == UART_LINE_CANCELLED) {
            Serial.println("[CANCEL]");
            return;
        }
        // UART_LINE_OK -> eco de la línea
        if (strlen(buf) == 0) {
            Serial.println(); // línea vacía
        } else {
            Serial.println(buf);
        }
        // También permitir cambiar de modo si el usuario escribe solo '0' y presiona Enter
        if (strlen(buf) == 1 && buf[0] == '0') {
            current = UART_MODE_NAVIGATION;
            uart_set_mode(current);
            Serial.println("Modo cambiado: NAVIGATION");
        }
    }
}


