#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <Arduino.h>
#include "uart.h"
#include "driver/uart.h"
#include <string.h>
#define UART_MAX_INPUT_LENGTH 128
#define UART_EVENT_QUEUE_SIZE 32



/*
  Módulo UART - uso y descripción

  Propósito:
    - Bufferiza datos entrantes desde la UART en una cola de eventos (vector de strings).
    - Soporta dos modos:
        * UART_MODE_NAVIGATION : cada byte recibido se convierte en un evento tipo "carácter"
        * UART_MODE_LINEINPUT  : los bytes se acumulan en un buffer auxiliar hasta ENTER o ESC.
            - ENTER -> la línea completa se empuja como evento tipo "string"
            - ESC   -> invalida la línea y se marca UART_LINE_CANCELLED

  API principal:
    - void uart_init(void);
        Inicializa la UART y el driver. Llamar una vez al inicio.

    - void uart_set_mode(data_mode_t mode);
        Cambia el modo entre NAVIGATION y LINEINPUT.

    - void uart_update(void);
        Debe llamarse con frecuencia (p. ej. en loop() o en una tarea) para leer bytes
        desde el driver y generar eventos internos. No bloquea.

    - char readChar(void);
        Devuelve el primer carácter del siguiente evento disponible (evento tipo carácter).
        Si no hay eventos devuelve '\0'. Útil en modo NAVIGATION.

    - uart_line_status_t readStringFromUart(char *out_str, int max_len);
        Si hay un evento (línea o carácter) copia la cadena al buffer del llamador:
          * Retorna UART_LINE_OK   -> una cadena fue devuelta (en LINEINPUT proviene de ENTER;
                                   en NAVIGATION devuelve el carácter como string de 1 byte)
          * Retorna UART_LINE_CANCELLED -> se presionó ESC y la línea fue cancelada
          * Retorna UART_LINE_NONE -> no hay eventos disponibles
        out_str se asegura null-terminated si max_len > 0.

  Notas de implementación:
    - Cola de eventos: tamaño UART_EVENT_QUEUE_SIZE (actualmente 32). Si la cola está llena
      nuevos eventos se descartan.
    - Longitud máxima de línea: UART_MAX_INPUT_LENGTH (actualmente 128).
    - La función uart_update() lee todos los bytes disponibles y crea eventos sin bloqueo.
    - En LINEINPUT backspace/edición no están implementados (posible mejora).
*/

/*
  Ejemplo de uso (comportamiento en loop):

  - Llamar uart_init() en setup y fijar modo inicial con uart_set_mode(...).
  - En cada iteración de loop() llamar uart_update() para procesar bytes entrantes.
  - Para modo NAVIGATION:
      * Usar readChar() para leer el siguiente carácter (devuelve '\0' si no hay).
      * Si el usuario presiona '0' (carácter simple) se alterna el modo NAVIGATION <-> LINEINPUT.
      * El ejemplo actual hace eco (loopback) de cada carácter vía Serial.write().

  - Para modo LINEINPUT:
      * Usar readStringFromUart(buf, sizeof(buf)) para obtener la próxima cadena.
      * Si retorna UART_LINE_CANCELLED -> la entrada fue cancelada (ESC).
      * Si retorna UART_LINE_OK -> buf contiene la línea (sin CR/LF).
      * En el ejemplo, si el usuario envía "0" y presiona Enter -> cambia a NAVIGATION.

  Recomendaciones:
    - Llamar uart_update() con suficiente frecuencia para evitar overflow del driver.
    - Si necesitas edición (backspace), captura '\b' y modifica el buffer auxiliar en uart_update.
    - Ajusta UART_EVENT_QUEUE_SIZE y UART_MAX_INPUT_LENGTH según memoria y uso.
*/

typedef enum {
    UART_MODE_NAVIGATION,
    UART_MODE_LINEINPUT
} data_mode_t;

typedef enum {
    UART_LINE_OK,
    UART_LINE_CANCELLED,
    UART_LINE_NONE
} uart_line_status_t;

void uart_init(void);
void uart_set_mode(data_mode_t mode);

/* Legacy / compat */
uart_line_status_t uart_get_line(char *out_str, int max_len);
char uart_get_char(void);
void uart_update(void);

/* New API requested */
char readChar(void);
uart_line_status_t readStringFromUart(char *out_str, int max_len);

#endif // UART_H