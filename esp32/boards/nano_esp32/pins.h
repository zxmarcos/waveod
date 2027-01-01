/*
 * Arduino Nano ESP32 (ABX00083). GPIO numbers from the Arduino core's variant (arduino_nano_nora). The light is
 * taken to be lit by a low level: to be checked on the board. Green's pin also straps the boot mode, so it is only
 * driven once the firmware runs.
 */
#define PIN_RED         46
#define PIN_GREEN       0
#define PIN_BLUE        45
#define LIGHT_LEVEL     0       /* the level that lights it */
#define PIN_BUTTON      5       /* D2 */
#define PIN_SDA         11      /* A4 */
#define PIN_SCL         12      /* A5 */
