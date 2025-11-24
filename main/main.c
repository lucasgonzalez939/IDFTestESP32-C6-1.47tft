/**
 * ============================================================================
 * ESP32-C6 con Display TFT Waveshare 1.47" (Controlador ST7789V)
 * ============================================================================
 * 
 * DESCRIPCIÓN GENERAL:
 * Este programa controla un display TFT de 1.47" con resolución 172x320 píxeles
 * usando el controlador ST7789V a través de interfaz SPI. También controla un
 * LED RGB WS2812 integrado en el ESP32-C6.
 * 
 * CARACTERÍSTICAS:
 * - Comunicación SPI a 40MHz para transferencia rápida de datos
 * - Formato de color RGB565 (16 bits por píxel)
 * - Driver completo para renderizado de texto con fuente 8x8
 * - Control de LED RGB mediante periférico RMT
 * - Funciones de dibujo: texto, rectángulos, relleno de pantalla
 * 
 * CÓMO EXTENDER ESTE PROGRAMA:
 * 
 * 1. AGREGAR NUEVAS FORMAS GEOMÉTRICAS:
 *    - Crea funciones similares a lcd_fill_rect()
 *    - Usa lcd_set_window() para definir el área
 *    - Envía píxeles con lcd_data()
 *    Ejemplo: lcd_draw_circle(), lcd_draw_line(), lcd_draw_triangle()
 * 
 * 2. CAMBIAR O AGREGAR FUENTES:
 *    - Modifica el array font8x8_basic[][] con nuevos diseños
 *    - Crea arrays adicionales para fuentes más grandes (16x16, etc.)
 *    - Usa generadores de fuentes bitmap online
 * 
 * 3. MOSTRAR IMÁGENES:
 *    - Convierte imágenes a arrays RGB565 con herramientas como GIMP
 *    - Usa lcd_set_window() para definir el área
 *    - Envía los datos de la imagen con lcd_data()
 * 
 * 4. INTEGRAR SENSORES:
 *    - Lee datos del sensor en el bucle principal o en una tarea FreeRTOS
 *    - Formatea los datos como string con snprintf()
 *    - Muestra en pantalla con lcd_draw_string()
 *    Ejemplo: temperatura, humedad, acelerómetro, etc.
 * 
 * 5. AGREGAR BOTONES/ENTRADAS:
 *    - Configura GPIOs como entrada con pull-up/pull-down
 *    - Lee estado con gpio_get_level()
 *    - Implementa debounce y manejo de eventos
 *    - Actualiza la interfaz según la entrada del usuario
 * 
 * 6. CREAR MENÚS E INTERFACES:
 *    - Define estructuras para ítems de menú
 *    - Usa lcd_fill_rect() para fondos y resaltados
 *    - Combina texto y gráficos para crear UI completa
 * 
 * 7. ANIMACIONES Y EFECTOS:
 *    - Usa vTaskDelay() para controlar velocidad de animación
 *    - Actualiza posiciones/colores en cada frame
 *    - Combina con efectos del LED RGB para feedback visual
 * 
 * 8. COMUNICACIÓN INALÁMBRICA:
 *    - Agrega WiFi o Bluetooth para recibir/enviar datos
 *    - Muestra información de red en pantalla
 *    - Implementa actualizaciones remotas del display
 * 
 * ESTRUCTURA DEL CÓDIGO:
 * - Líneas 60-120:   Funciones de comunicación SPI con el display
 * - Líneas 125-180:  Inicialización del display ST7789V
 * - Líneas 185-230:  Funciones de dibujo básicas (ventana, relleno, color)
 * - Líneas 235-470:  Sistema de texto y fuente 8x8
 * - Líneas 475-520:  Control del LED RGB WS2812
 * - Líneas 525-fin:  Programa principal con secuencia de demos
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"    // Sistema operativo en tiempo real
#include "freertos/task.h"         // Para crear tareas y delays
#include "driver/spi_master.h"     // Driver del bus SPI para el display
#include "driver/gpio.h"           // Control de pines GPIO
#include "driver/rmt_tx.h"         // Periférico RMT para LED RGB
#include "led_strip.h"             // Librería para LEDs WS2812
#include "esp_log.h"               // Sistema de logging para debug

static const char *TAG = "TFT_ST7789"; // Tag para mensajes de log

// ============================================================================
// CONFIGURACIÓN DE PINES - Ajusta estos valores según tu conexión física
// ============================================================================
/**
 * PINOUT DEL DISPLAY TFT:
 * Estos pines conectan el ESP32-C6 con el display mediante SPI
 * 
 * MOSI (Master Out Slave In): Envía datos del ESP32 al display
 * CLK (Clock): Señal de reloj para sincronizar la comunicación SPI
 * CS (Chip Select): Activa/desactiva el display (LOW = activo)
 * DC (Data/Command): Indica si se envía comando (LOW) o datos (HIGH)
 * RST (Reset): Reinicia el controlador del display (LOW = reset)
 * BCKL (Backlight): Enciende/apaga la retroiluminación del display
 * 
 * IMPORTANTE: Verifica estos pines con tu esquema de conexión
 */
#define PIN_NUM_MOSI    6   // GPIO para datos SPI
#define PIN_NUM_CLK     7   // GPIO para reloj SPI
#define PIN_NUM_CS      14  // GPIO para Chip Select
#define PIN_NUM_DC      15  // GPIO para Data/Command
#define PIN_NUM_RST     21  // GPIO para Reset
#define PIN_NUM_BCKL    22  // GPIO para Backlight

/**
 * LED RGB INTEGRADO:
 * El ESP32-C6 tiene un LED WS2812 (NeoPixel) integrado que puede mostrar
 * 16.7 millones de colores. Se controla mediante el periférico RMT.
 */
#define PIN_NUM_LED     8   // GPIO del LED WS2812 en ESP32-C6

// ============================================================================
// ESPECIFICACIONES DEL DISPLAY
// ============================================================================
/**
 * DIMENSIONES:
 * El display tiene 172 columnas (ancho) y 320 filas (alto)
 * Sistema de coordenadas: (0,0) está en la esquina superior izquierda
 * 
 * OFFSETS:
 * Algunos displays tienen un desplazamiento interno en el framebuffer.
 * COLSTART y ROWSTART compensan este desplazamiento para alinear la imagen.
 * Si ves franjas o la imagen desplazada, ajusta estos valores.
 * 
 * PARA EXPERIMENTAR:
 * - Cambia COLSTART en incrementos de 1 si la imagen está desplazada horizontalmente
 * - Cambia ROWSTART si hay desplazamiento vertical
 */
#define TFT_WIDTH       172  // Ancho en píxeles
#define TFT_HEIGHT      320  // Alto en píxeles

#define COLSTART        34   // Offset horizontal (ajustar si hay desalineación)
#define ROWSTART        0    // Offset vertical (ajustar si es necesario)

// CONFIGURACIÓN DEL LED WS2812
#define LED_STRIP_NUM   1    // Cantidad de LEDs en la tira (solo 1 integrado)

// ============================================================================
// COMANDOS DEL CONTROLADOR ST7789V
// ============================================================================
/**
 * COMANDOS PRINCIPALES:
 * El ST7789V se controla enviando comandos de 1 byte seguidos de datos.
 * Cada comando tiene una función específica en la inicialización y operación.
 * 
 * PARA EXTENDER:
 * Consulta el datasheet del ST7789V para más comandos disponibles:
 * - 0x51: Control de brillo (Write Display Brightness)
 * - 0x26: Gamma Set (ajuste de curva gamma)
 * - 0x37: Vertical Scrolling Start Address
 * - 0x13: Normal Display Mode Off (partial mode)
 * 
 * EJEMPLOS DE USO AVANZADO:
 * - Implementar scroll vertical para texto largo
 * - Ajustar brillo dinámicamente según luz ambiente
 * - Crear efectos de fade con control de brillo
 */
#define ST7789_NOP      0x00  // No Operation (comando vacío)
#define ST7789_SWRESET  0x01  // Software Reset (reinicia el controlador)
#define ST7789_SLPOUT   0x11  // Sleep Out (sale del modo de bajo consumo)
#define ST7789_NORON    0x13  // Normal Display Mode On (modo de display normal)
#define ST7789_INVON    0x21  // Display Inversion On (invierte los colores)
#define ST7789_DISPON   0x29  // Display On (enciende el display)
#define ST7789_CASET    0x2A  // Column Address Set (define ventana horizontal)
#define ST7789_RASET    0x2B  // Row Address Set (define ventana vertical)
#define ST7789_RAMWR    0x2C  // Memory Write (escribe datos de píxeles)
#define ST7789_MADCTL   0x36  // Memory Data Access Control (rotación y orden RGB)
#define ST7789_COLMOD   0x3A  // Interface Pixel Format (bits por píxel)

// ============================================================================
// VARIABLES GLOBALES
// ============================================================================
spi_device_handle_t spi;        // Handle del dispositivo SPI (display)
led_strip_handle_t led_strip;   // Handle del LED RGB WS2812

// Send a command to the LCD
void lcd_cmd(const uint8_t cmd)
{
    esp_err_t ret;
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));
    t.length = 8;
    t.tx_buffer = &cmd;
    t.user = (void*)0; // D/C line low for command
    ret = spi_device_polling_transmit(spi, &t);
    assert(ret == ESP_OK);
}

// Send data to the LCD
void lcd_data(const uint8_t *data, int len)
{
    esp_err_t ret;
    spi_transaction_t t;
    if (len == 0) return;
    memset(&t, 0, sizeof(t));
    t.length = len * 8;
    t.tx_buffer = data;
    t.user = (void*)1; // D/C line high for data
    ret = spi_device_polling_transmit(spi, &t);
    assert(ret == ESP_OK);
}

// Pre-transmission callback - sets D/C line
void lcd_spi_pre_transfer_callback(spi_transaction_t *t)
{
    int dc = (int)t->user;
    gpio_set_level(PIN_NUM_DC, dc);
}

// Initialize the display
void lcd_init(void)
{
    // Reset the display
    gpio_set_level(PIN_NUM_RST, 0);
    vTaskDelay(100 / portTICK_PERIOD_MS);
    gpio_set_level(PIN_NUM_RST, 1);
    vTaskDelay(100 / portTICK_PERIOD_MS);

    ESP_LOGI(TAG, "Initializing ST7789 display...");

    // Software reset
    lcd_cmd(ST7789_SWRESET);
    vTaskDelay(150 / portTICK_PERIOD_MS);

    // Out of sleep mode
    lcd_cmd(ST7789_SLPOUT);
    vTaskDelay(150 / portTICK_PERIOD_MS);

    // Color mode - 16-bit color (RGB565)
    lcd_cmd(ST7789_COLMOD);
    uint8_t data[1] = {0x05}; // 16-bit color
    lcd_data(data, 1);

    // Memory data access control (rotation and BGR)
    lcd_cmd(ST7789_MADCTL);
    data[0] = 0x00; // RGB order, normal orientation
    lcd_data(data, 1);

    // Inversion on
    lcd_cmd(ST7789_INVON);
    vTaskDelay(10 / portTICK_PERIOD_MS);

    // Normal display mode on
    lcd_cmd(ST7789_NORON);
    vTaskDelay(10 / portTICK_PERIOD_MS);

    // Display on
    lcd_cmd(ST7789_DISPON);
    vTaskDelay(100 / portTICK_PERIOD_MS);

    // Turn on backlight
    gpio_set_level(PIN_NUM_BCKL, 1);

    ESP_LOGI(TAG, "Display initialized successfully");
}

// Set drawing window
void lcd_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint8_t data[4];

    // Apply offsets to fix display alignment
    x0 += COLSTART;
    x1 += COLSTART;
    y0 += ROWSTART;
    y1 += ROWSTART;

    // Column address set
    lcd_cmd(ST7789_CASET);
    data[0] = (x0 >> 8) & 0xFF;
    data[1] = x0 & 0xFF;
    data[2] = (x1 >> 8) & 0xFF;
    data[3] = x1 & 0xFF;
    lcd_data(data, 4);

    // Row address set
    lcd_cmd(ST7789_RASET);
    data[0] = (y0 >> 8) & 0xFF;
    data[1] = y0 & 0xFF;
    data[2] = (y1 >> 8) & 0xFF;
    data[3] = y1 & 0xFF;
    lcd_data(data, 4);

    // Write to RAM
    lcd_cmd(ST7789_RAMWR);
}

// Fill screen with a color
void lcd_fill_screen(uint16_t color)
{
    lcd_set_window(0, 0, TFT_WIDTH - 1, TFT_HEIGHT - 1);

    uint16_t color_swapped = (color >> 8) | (color << 8); // Swap bytes for big-endian
    uint8_t line[TFT_WIDTH * 2];

    // Fill line buffer
    for (int i = 0; i < TFT_WIDTH; i++) {
        line[i * 2] = color_swapped >> 8;
        line[i * 2 + 1] = color_swapped & 0xFF;
    }

    // Send line by line
    for (int i = 0; i < TFT_HEIGHT; i++) {
        lcd_data(line, TFT_WIDTH * 2);
    }

    ESP_LOGI(TAG, "Screen filled with color 0x%04X", color);
}

// RGB565 color helper
uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// Simple 8x8 font (ASCII 32-127)
// Each character is 8 bytes, each byte represents a row
static const uint8_t font8x8_basic[96][8] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   // Space
    {0x18, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x18, 0x00},   // !
    {0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   // "
    {0x36, 0x36, 0x7F, 0x36, 0x7F, 0x36, 0x36, 0x00},   // #
    {0x0C, 0x3E, 0x03, 0x1E, 0x30, 0x1F, 0x0C, 0x00},   // $
    {0x00, 0x63, 0x33, 0x18, 0x0C, 0x66, 0x63, 0x00},   // %
    {0x1C, 0x36, 0x1C, 0x6E, 0x3B, 0x33, 0x6E, 0x00},   // &
    {0x06, 0x06, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00},   // '
    {0x18, 0x0C, 0x06, 0x06, 0x06, 0x0C, 0x18, 0x00},   // (
    {0x06, 0x0C, 0x18, 0x18, 0x18, 0x0C, 0x06, 0x00},   // )
    {0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00},   // *
    {0x00, 0x0C, 0x0C, 0x3F, 0x0C, 0x0C, 0x00, 0x00},   // +
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x06},   // ,
    {0x00, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x00},   // -
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x00},   // .
    {0x60, 0x30, 0x18, 0x0C, 0x06, 0x03, 0x01, 0x00},   // /
    {0x3E, 0x63, 0x73, 0x7B, 0x6F, 0x67, 0x3E, 0x00},   // 0
    {0x0C, 0x0E, 0x0C, 0x0C, 0x0C, 0x0C, 0x3F, 0x00},   // 1
    {0x1E, 0x33, 0x30, 0x1C, 0x06, 0x33, 0x3F, 0x00},   // 2
    {0x1E, 0x33, 0x30, 0x1C, 0x30, 0x33, 0x1E, 0x00},   // 3
    {0x38, 0x3C, 0x36, 0x33, 0x7F, 0x30, 0x78, 0x00},   // 4
    {0x3F, 0x03, 0x1F, 0x30, 0x30, 0x33, 0x1E, 0x00},   // 5
    {0x1C, 0x06, 0x03, 0x1F, 0x33, 0x33, 0x1E, 0x00},   // 6
    {0x3F, 0x33, 0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x00},   // 7
    {0x1E, 0x33, 0x33, 0x1E, 0x33, 0x33, 0x1E, 0x00},   // 8
    {0x1E, 0x33, 0x33, 0x3E, 0x30, 0x18, 0x0E, 0x00},   // 9
    {0x00, 0x0C, 0x0C, 0x00, 0x00, 0x0C, 0x0C, 0x00},   // :
    {0x00, 0x0C, 0x0C, 0x00, 0x00, 0x0C, 0x0C, 0x06},   // ;
    {0x18, 0x0C, 0x06, 0x03, 0x06, 0x0C, 0x18, 0x00},   // <
    {0x00, 0x00, 0x3F, 0x00, 0x00, 0x3F, 0x00, 0x00},   // =
    {0x06, 0x0C, 0x18, 0x30, 0x18, 0x0C, 0x06, 0x00},   // >
    {0x1E, 0x33, 0x30, 0x18, 0x0C, 0x00, 0x0C, 0x00},   // ?
    {0x3E, 0x63, 0x7B, 0x7B, 0x7B, 0x03, 0x1E, 0x00},   // @
    {0x0C, 0x1E, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x00},   // A
    {0x3F, 0x66, 0x66, 0x3E, 0x66, 0x66, 0x3F, 0x00},   // B
    {0x3C, 0x66, 0x03, 0x03, 0x03, 0x66, 0x3C, 0x00},   // C
    {0x1F, 0x36, 0x66, 0x66, 0x66, 0x36, 0x1F, 0x00},   // D
    {0x7F, 0x46, 0x16, 0x1E, 0x16, 0x46, 0x7F, 0x00},   // E
    {0x7F, 0x46, 0x16, 0x1E, 0x16, 0x06, 0x0F, 0x00},   // F
    {0x3C, 0x66, 0x03, 0x03, 0x73, 0x66, 0x7C, 0x00},   // G
    {0x33, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33, 0x00},   // H
    {0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // I
    {0x78, 0x30, 0x30, 0x30, 0x33, 0x33, 0x1E, 0x00},   // J
    {0x67, 0x66, 0x36, 0x1E, 0x36, 0x66, 0x67, 0x00},   // K
    {0x0F, 0x06, 0x06, 0x06, 0x46, 0x66, 0x7F, 0x00},   // L
    {0x63, 0x77, 0x7F, 0x7F, 0x6B, 0x63, 0x63, 0x00},   // M
    {0x63, 0x67, 0x6F, 0x7B, 0x73, 0x63, 0x63, 0x00},   // N
    {0x1C, 0x36, 0x63, 0x63, 0x63, 0x36, 0x1C, 0x00},   // O
    {0x3F, 0x66, 0x66, 0x3E, 0x06, 0x06, 0x0F, 0x00},   // P
    {0x1E, 0x33, 0x33, 0x33, 0x3B, 0x1E, 0x38, 0x00},   // Q
    {0x3F, 0x66, 0x66, 0x3E, 0x36, 0x66, 0x67, 0x00},   // R
    {0x1E, 0x33, 0x07, 0x0E, 0x38, 0x33, 0x1E, 0x00},   // S
    {0x3F, 0x2D, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // T
    {0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x3F, 0x00},   // U
    {0x33, 0x33, 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x00},   // V
    {0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63, 0x00},   // W
    {0x63, 0x63, 0x36, 0x1C, 0x1C, 0x36, 0x63, 0x00},   // X
    {0x33, 0x33, 0x33, 0x1E, 0x0C, 0x0C, 0x1E, 0x00},   // Y
    {0x7F, 0x63, 0x31, 0x18, 0x4C, 0x66, 0x7F, 0x00},   // Z
    {0x1E, 0x06, 0x06, 0x06, 0x06, 0x06, 0x1E, 0x00},   // [
    {0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x40, 0x00},   // Backslash
    {0x1E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1E, 0x00},   // ]
    {0x08, 0x1C, 0x36, 0x63, 0x00, 0x00, 0x00, 0x00},   // ^
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF},   // _
    {0x0C, 0x0C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00},   // `
    {0x00, 0x00, 0x1E, 0x30, 0x3E, 0x33, 0x6E, 0x00},   // a
    {0x07, 0x06, 0x06, 0x3E, 0x66, 0x66, 0x3B, 0x00},   // b
    {0x00, 0x00, 0x1E, 0x33, 0x03, 0x33, 0x1E, 0x00},   // c
    {0x38, 0x30, 0x30, 0x3e, 0x33, 0x33, 0x6E, 0x00},   // d
    {0x00, 0x00, 0x1E, 0x33, 0x3f, 0x03, 0x1E, 0x00},   // e
    {0x1C, 0x36, 0x06, 0x0f, 0x06, 0x06, 0x0F, 0x00},   // f
    {0x00, 0x00, 0x6E, 0x33, 0x33, 0x3E, 0x30, 0x1F},   // g
    {0x07, 0x06, 0x36, 0x6E, 0x66, 0x66, 0x67, 0x00},   // h
    {0x0C, 0x00, 0x0E, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // i
    {0x30, 0x00, 0x30, 0x30, 0x30, 0x33, 0x33, 0x1E},   // j
    {0x07, 0x06, 0x66, 0x36, 0x1E, 0x36, 0x67, 0x00},   // k
    {0x0E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // l
    {0x00, 0x00, 0x33, 0x7F, 0x7F, 0x6B, 0x63, 0x00},   // m
    {0x00, 0x00, 0x1F, 0x33, 0x33, 0x33, 0x33, 0x00},   // n
    {0x00, 0x00, 0x1E, 0x33, 0x33, 0x33, 0x1E, 0x00},   // o
    {0x00, 0x00, 0x3B, 0x66, 0x66, 0x3E, 0x06, 0x0F},   // p
    {0x00, 0x00, 0x6E, 0x33, 0x33, 0x3E, 0x30, 0x78},   // q
    {0x00, 0x00, 0x3B, 0x6E, 0x66, 0x06, 0x0F, 0x00},   // r
    {0x00, 0x00, 0x3E, 0x03, 0x1E, 0x30, 0x1F, 0x00},   // s
    {0x08, 0x0C, 0x3E, 0x0C, 0x0C, 0x2C, 0x18, 0x00},   // t
    {0x00, 0x00, 0x33, 0x33, 0x33, 0x33, 0x6E, 0x00},   // u
    {0x00, 0x00, 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x00},   // v
    {0x00, 0x00, 0x63, 0x6B, 0x7F, 0x7F, 0x36, 0x00},   // w
    {0x00, 0x00, 0x63, 0x36, 0x1C, 0x36, 0x63, 0x00},   // x
    {0x00, 0x00, 0x33, 0x33, 0x33, 0x3E, 0x30, 0x1F},   // y
    {0x00, 0x00, 0x3F, 0x19, 0x0C, 0x26, 0x3F, 0x00},   // z
    {0x38, 0x0C, 0x0C, 0x07, 0x0C, 0x0C, 0x38, 0x00},   // {
    {0x18, 0x18, 0x18, 0x00, 0x18, 0x18, 0x18, 0x00},   // |
    {0x07, 0x0C, 0x0C, 0x38, 0x0C, 0x0C, 0x07, 0x00},   // }
    {0x6E, 0x3B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   // ~
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}    // DEL
};

// Draw a single character
void lcd_draw_char(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg_color)
{
    if (c < 32 || c > 127) c = 32; // Replace invalid chars with space
    const uint8_t *glyph = font8x8_basic[c - 32];
    
    uint16_t color_swapped = (color >> 8) | (color << 8);
    uint16_t bg_swapped = (bg_color >> 8) | (bg_color << 8);
    
    lcd_set_window(x, y, x + 7, y + 7);
    
    uint8_t line[16]; // 8 pixels * 2 bytes per pixel
    
    for (int row = 0; row < 8; row++) {
        uint8_t bits = glyph[row];
        for (int col = 0; col < 8; col++) {
            uint16_t pixel = (bits & (1 << col)) ? color_swapped : bg_swapped;
            line[col * 2] = pixel >> 8;
            line[col * 2 + 1] = pixel & 0xFF;
        }
        lcd_data(line, 16);
    }
}

// Draw a string
void lcd_draw_string(uint16_t x, uint16_t y, const char *str, uint16_t color, uint16_t bg_color)
{
    uint16_t start_x = x;
    while (*str) {
        if (*str == '\n') {
            y += 10; // Move to next line (8 pixels + 2 spacing)
            x = start_x;
        } else {
            lcd_draw_char(x, y, *str, color, bg_color);
            x += 8; // Move to next character position
        }
        str++;
    }
}

// Draw a filled rectangle
void lcd_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    lcd_set_window(x, y, x + w - 1, y + h - 1);
    
    uint16_t color_swapped = (color >> 8) | (color << 8);
    uint8_t line[w * 2];
    
    for (int i = 0; i < w; i++) {
        line[i * 2] = color_swapped >> 8;
        line[i * 2 + 1] = color_swapped & 0xFF;
    }
    
    for (int i = 0; i < h; i++) {
        lcd_data(line, w * 2);
    }
}

// Initialize WS2812 LED
void led_init(void)
{
    ESP_LOGI(TAG, "Initializing WS2812 LED...");
    
    // LED Strip configuration
    led_strip_config_t strip_config = {
        .strip_gpio_num = PIN_NUM_LED,
        .max_leds = LED_STRIP_NUM,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
        .flags.invert_out = false,
    };

    // LED Strip RMT configuration
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };

    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    
    // Clear LED (turn off)
    led_strip_clear(led_strip);
    
    ESP_LOGI(TAG, "WS2812 LED initialized");
}

// Set LED color
void led_set_color(uint8_t r, uint8_t g, uint8_t b)
{
    led_strip_set_pixel(led_strip, 0, r, g, b);
    led_strip_refresh(led_strip);
}

void app_main(void)
{
    esp_err_t ret;

    ESP_LOGI(TAG, "Starting ESP32-C6 TFT Display Example");

    // Initialize GPIO for DC, RST, and Backlight
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << PIN_NUM_DC) | (1ULL << PIN_NUM_RST) | (1ULL << PIN_NUM_BCKL),
        .pull_down_en = 0,
        .pull_up_en = 0,
    };
    gpio_config(&io_conf);

    // Initialize WS2812 LED
    led_init();

    // Initialize backlight off
    gpio_set_level(PIN_NUM_BCKL, 0);

    // Initialize SPI bus
    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = PIN_NUM_MOSI,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = TFT_WIDTH * TFT_HEIGHT * 2 + 8,
    };

    ret = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    ESP_ERROR_CHECK(ret);

    // Attach the LCD to the SPI bus
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 40 * 1000 * 1000, // 40 MHz
        .mode = 0,                           // SPI mode 0
        .spics_io_num = PIN_NUM_CS,
        .queue_size = 7,
        .pre_cb = lcd_spi_pre_transfer_callback,
    };

    ret = spi_bus_add_device(SPI2_HOST, &devcfg, &spi);
    ESP_ERROR_CHECK(ret);

    // Initialize the LCD
    lcd_init();

    // Demo: Display test with text
    ESP_LOGI(TAG, "Starting display test with text and RGB LED...");

    // LED Color Test
    ESP_LOGI(TAG, "Test 0: RGB LED Color Test");
    lcd_fill_screen(rgb565(0, 0, 0));
    lcd_draw_string(10, 10, "RGB LED Test", rgb565(255, 255, 255), rgb565(0, 0, 0));
    
    // Red
    lcd_draw_string(10, 30, "Color: RED", rgb565(255, 0, 0), rgb565(0, 0, 0));
    led_set_color(50, 0, 0);
    ESP_LOGI(TAG, "LED: RED");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // Green
    lcd_draw_string(10, 30, "Color: GREEN  ", rgb565(0, 255, 0), rgb565(0, 0, 0));
    led_set_color(0, 50, 0);
    ESP_LOGI(TAG, "LED: GREEN");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // Blue
    lcd_draw_string(10, 30, "Color: BLUE   ", rgb565(0, 0, 255), rgb565(0, 0, 0));
    led_set_color(0, 0, 50);
    ESP_LOGI(TAG, "LED: BLUE");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // Yellow
    lcd_draw_string(10, 30, "Color: YELLOW ", rgb565(255, 255, 0), rgb565(0, 0, 0));
    led_set_color(50, 50, 0);
    ESP_LOGI(TAG, "LED: YELLOW");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // Cyan
    lcd_draw_string(10, 30, "Color: CYAN   ", rgb565(0, 255, 255), rgb565(0, 0, 0));
    led_set_color(0, 50, 50);
    ESP_LOGI(TAG, "LED: CYAN");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // Magenta
    lcd_draw_string(10, 30, "Color: MAGENTA", rgb565(255, 0, 255), rgb565(0, 0, 0));
    led_set_color(50, 0, 50);
    ESP_LOGI(TAG, "LED: MAGENTA");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // White
    lcd_draw_string(10, 30, "Color: WHITE  ", rgb565(255, 255, 255), rgb565(0, 0, 0));
    led_set_color(50, 50, 50);
    ESP_LOGI(TAG, "LED: WHITE");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // Off
    lcd_draw_string(10, 30, "Color: OFF    ", rgb565(128, 128, 128), rgb565(0, 0, 0));
    led_set_color(0, 0, 0);
    ESP_LOGI(TAG, "LED: OFF");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    vTaskDelay(500 / portTICK_PERIOD_MS);

    // Test 1: White text on black background
    ESP_LOGI(TAG, "Test 1: White text");
    lcd_fill_screen(rgb565(0, 0, 0));
    lcd_draw_string(10, 10, "ESP32-C6", rgb565(255, 255, 255), rgb565(0, 0, 0));
    lcd_draw_string(10, 25, "Waveshare", rgb565(255, 255, 255), rgb565(0, 0, 0));
    lcd_draw_string(10, 40, "1.47\" TFT", rgb565(255, 255, 255), rgb565(0, 0, 0));
    lcd_draw_string(10, 55, "172x320", rgb565(255, 255, 255), rgb565(0, 0, 0));
    lcd_draw_string(10, 70, "LED: OK", rgb565(0, 255, 0), rgb565(0, 0, 0));
    vTaskDelay(3000 / portTICK_PERIOD_MS);

    // Test 2: Color bars
    ESP_LOGI(TAG, "Test 2: Color bars");
    lcd_fill_screen(rgb565(0, 0, 0));
    int bar_height = TFT_HEIGHT / 7;
    lcd_fill_rect(0, bar_height * 0, TFT_WIDTH, bar_height, rgb565(255, 0, 0));     // Red
    lcd_fill_rect(0, bar_height * 1, TFT_WIDTH, bar_height, rgb565(0, 255, 0));     // Green
    lcd_fill_rect(0, bar_height * 2, TFT_WIDTH, bar_height, rgb565(0, 0, 255));     // Blue
    lcd_fill_rect(0, bar_height * 3, TFT_WIDTH, bar_height, rgb565(255, 255, 0));   // Yellow
    lcd_fill_rect(0, bar_height * 4, TFT_WIDTH, bar_height, rgb565(255, 0, 255));   // Magenta
    lcd_fill_rect(0, bar_height * 5, TFT_WIDTH, bar_height, rgb565(0, 255, 255));   // Cyan
    lcd_fill_rect(0, bar_height * 6, TFT_WIDTH, bar_height, rgb565(255, 255, 255)); // White
    vTaskDelay(3000 / portTICK_PERIOD_MS);

    // Test 3: Text on colored backgrounds
    ESP_LOGI(TAG, "Test 3: Colored text");
    lcd_fill_screen(rgb565(0, 0, 128)); // Dark blue background
    
    lcd_draw_string(10, 20, "RED", rgb565(255, 0, 0), rgb565(0, 0, 128));
    lcd_draw_string(10, 40, "GREEN", rgb565(0, 255, 0), rgb565(0, 0, 128));
    lcd_draw_string(10, 60, "BLUE", rgb565(0, 0, 255), rgb565(0, 0, 128));
    lcd_draw_string(10, 80, "YELLOW", rgb565(255, 255, 0), rgb565(0, 0, 128));
    lcd_draw_string(10, 100, "CYAN", rgb565(0, 255, 255), rgb565(0, 0, 128));
    lcd_draw_string(10, 120, "MAGENTA", rgb565(255, 0, 255), rgb565(0, 0, 128));
    lcd_draw_string(10, 140, "WHITE", rgb565(255, 255, 255), rgb565(0, 0, 128));
    
    lcd_draw_string(10, 180, "Display Test", rgb565(255, 255, 255), rgb565(0, 0, 128));
    lcd_draw_string(10, 200, "Successful!", rgb565(0, 255, 0), rgb565(0, 0, 128));
    vTaskDelay(3000 / portTICK_PERIOD_MS);

    // Test 4: Counter demo
    ESP_LOGI(TAG, "Test 4: Counter demo");
    lcd_fill_screen(rgb565(0, 0, 0));
    lcd_draw_string(20, 10, "Counter Demo", rgb565(255, 255, 255), rgb565(0, 0, 0));
    
    char buffer[32];
    for (int i = 0; i < 20; i++) {
        snprintf(buffer, sizeof(buffer), "Count: %d  ", i);
        lcd_draw_string(20, 40, buffer, rgb565(0, 255, 0), rgb565(0, 0, 0));
        
        snprintf(buffer, sizeof(buffer), "Hex: 0x%02X  ", i);
        lcd_draw_string(20, 60, buffer, rgb565(255, 255, 0), rgb565(0, 0, 0));
        
        vTaskDelay(200 / portTICK_PERIOD_MS);
    }
    
    vTaskDelay(2000 / portTICK_PERIOD_MS);

    // Continuous loop - cycle through colors with text
    ESP_LOGI(TAG, "Starting continuous demo loop...");
    int counter = 0;
    
    while (1) {
        // Cycle through different background colors with info text
        uint16_t bg_colors[] = {
            rgb565(0, 0, 0),      // Black
            rgb565(128, 0, 0),    // Dark Red
            rgb565(0, 128, 0),    // Dark Green
            rgb565(0, 0, 128),    // Dark Blue
            rgb565(128, 128, 0),  // Dark Yellow
        };
        
        const char *color_names[] = {
            "Black",
            "Dark Red",
            "Dark Green",
            "Dark Blue",
            "Dark Yellow"
        };
        
        int color_idx = (counter / 5) % 5;
        
        lcd_fill_screen(bg_colors[color_idx]);
        
        lcd_draw_string(10, 10, "ESP32-C6 TFT", rgb565(255, 255, 255), bg_colors[color_idx]);
        lcd_draw_string(10, 30, "Display Test", rgb565(255, 255, 255), bg_colors[color_idx]);
        
        snprintf(buffer, sizeof(buffer), "BG: %s", color_names[color_idx]);
        lcd_draw_string(10, 60, buffer, rgb565(255, 255, 0), bg_colors[color_idx]);
        
        snprintf(buffer, sizeof(buffer), "Loop: %d", counter);
        lcd_draw_string(10, 90, buffer, rgb565(0, 255, 255), bg_colors[color_idx]);
        
        // Cycle LED through RGB colors
        uint8_t led_colors[][3] = {
            {50, 0, 0},    // Red
            {0, 50, 0},    // Green
            {0, 0, 50},    // Blue
            {50, 50, 0},   // Yellow
            {0, 50, 50},   // Cyan
            {50, 0, 50},   // Magenta
        };
        
        const char *led_color_names[] = {
            "Red    ", "Green  ", "Blue   ",
            "Yellow ", "Cyan   ", "Magenta"
        };
        
        int led_idx = counter % 6;
        led_set_color(led_colors[led_idx][0], led_colors[led_idx][1], led_colors[led_idx][2]);
        
        snprintf(buffer, sizeof(buffer), "LED: %s", led_color_names[led_idx]);
        lcd_draw_string(10, 120, buffer, rgb565(0, 255, 0), bg_colors[color_idx]);
        
        lcd_draw_string(10, 150, "Status: OK", rgb565(0, 255, 0), bg_colors[color_idx]);
        
        ESP_LOGI(TAG, "Loop %d - Background: %s - LED: %s", counter, color_names[color_idx], led_color_names[led_idx]);
        
        counter++;
        vTaskDelay(2000 / portTICK_PERIOD_MS);
    }
}
