#include "proteus_l476_compat.h"
#include "lcd.h"
#include "adc.h"
#include <stdbool.h>

#define PIN_LED1 4            // PA4
#define PIN_LED2 5            // PA5
#define PIN_LED3 6            // PA6
#define PIN_LED4 7            // PA7
#define PIN_BUZZER 9          // PA9
#define PIN_TEMP_SENSOR 0     // PC0
#define PIN_LIGHT_SENSOR 1    // PC1
#define PIN_HUMIDITY_SENSOR 2 // PC2
#define PIN_Select_1 11       // PC11
#define PIN_Select_2 12       // PC12
#define PIN_MAIN_BUTTON 13    // PC13

#define VREF 3.3f
#define VS 3.3f        // input voltage to sensor
#define TEMP_LOW 20.0  // minimum temp in deg C
#define TEMP_HIGH 26.0 // maximum temp in deg C
#define HUM_LOW 30.0   // minimum %RH
#define HUM_HIGH 60.0  // maximum %RH
#define DARK_V 3.27    // voltage boundary for dark

#define LCD_COLS 16
#define DEBOUNCE_MS 30
#define LED_MASK (0XFUL << 4)

float round_to_one_decimal(float x)
{
    float scaled = x * 10.0f;
    if (scaled > 0.0)
        scaled += 0.5;
    else
        scaled -= 0.5;
    int32_t rounded_int = (int32_t)scaled;
    return (float)rounded_int / 10.0;
}

bool is_button_pressed(int pin)
{
    if (GPIOC->IDR & (1UL << pin))
        return false;
    Delay(DEBOUNCE_MS);
    return !(GPIOC->IDR & (1UL << pin));
}

void move_right(void)
{
    for (int i = PIN_LED1; i <= PIN_LED4 && is_button_pressed(PIN_MAIN_BUTTON); i++)
    {
        GPIOA->ODR |= (1UL << i);
        Delay(50);
        GPIOA->ODR &= ~(1UL << i);
        Delay(50);
    }
}

void move_left(void)
{
    for (int i = PIN_LED4; i >= PIN_LED1 && is_button_pressed(PIN_MAIN_BUTTON); i--)
    {
        GPIOA->ODR |= (1UL << i);
        Delay(50);
        GPIOA->ODR &= ~(1UL << i);
        Delay(50);
    }
}
int startup_animation(void)
{
    int dot;

    lcd_clear();
    lcd_puts("Initializing"); // 12 characters to be displayed

    for (dot = 0; dot < 4 && is_button_pressed(PIN_MAIN_BUTTON); dot++)
    { // 16-12 = 4 dots to be displayed
        lcd_putc('.');
        move_right(); // diplay LEDs left to right
        move_left();  // display LEDS right to left
    }
    if (!is_button_pressed(PIN_MAIN_BUTTON))
    { // startup button released while starting up
        GPIOA->ODR &= ~(LED_MASK);
        lcd_clear();
        return 0;
    }
    lcd_clear();
    return 1;
}

float temp_in_fehrenhit(float old_temp)
{
    return old_temp * 9.0 / 5.0 + 32.0;
}

int main(void)
{
    uint16_t temp_reading, light_reading; // raw ADC counts (0 to 4095)
    float temp_analog, light_analog;      // sensor voltages
    float humidity_reading;               // humidity sensor voltage
    float tempreature;                    // deg C
    float rh;                             // % relative humidity
    int on = 0;                           // 1 while the system is running
    int mode;                             // selector: 0 temp C, 1 humidity, 2 light, 3 temp F
    int out;                              // 1 if the selected sensor is out of range
    const char *status;                   // text for the sensor status (LCD second line)

    RCC->AHB2ENR |= 7UL; // enabling clock for ports A,B,C

    // initializing pins for LEDS (PA4-PA7)
    for (int i = PIN_LED1; i <= PIN_LED4; i++)
    {
        GPIOA->MODER &= ~(3UL << 2 * i);
        GPIOA->MODER |= (1UL << 2 * i);
    }

    // initialzing pin for buzzer (PA9)
    GPIOA->MODER &= ~(3UL << 2 * PIN_BUZZER);
    GPIOA->MODER |= (1UL << 2 * PIN_BUZZER);

    // initailizing pin for push-buttons (PC11,12,13)
    for (int i = 11; i < 14; i++)
    {
        GPIOC->MODER &= ~(3UL << 2 * i);
        GPIOC->PUPDR &= ~(3ul << 2 * i); // no pull-up/pull-down (buttons connected to external resistors)
    }

    // PCO, PC1, PC2 : Analog mode for the three sensors
    for (int i = 0; i < 3; i++)
    {
        GPIOC->MODER |= (3UL << 2 * i);
    }

    lcd_init();
    ADC1_Init(0, 1, 7);

    while (1)
    {
        // main button released: everything off
        if (!(is_button_pressed(PIN_MAIN_BUTTON)))
        {
            if (on)
            {
                on = 0;
                GPIOA->ODR &= ~(0xFUL << PIN_LED1); // LEDs off
                GPIOA->ODR &= ~(1UL << PIN_BUZZER); // buzzer off
                lcd_clear();
            }
            continue;
        }

        if (!on)
        {
            if (!startup_animation())
                continue;
            on = 1;
        }

        // ADC1_Init(0,1,7); //PC0
        ADC1->SQR3 &= ~ADC_SQR3_SQ1; // Clear 1st conversion slot
        ADC1->SQR3 |= (10UL & 0x1F); // Asssign the channel to be used in SQR3
        temp_reading = Read_ADC1();
        temp_analog = (temp_reading / 4095.0) * VREF;
        tempreature = (temp_analog - 0.5) / 0.01;
        tempreature = round_to_one_decimal(tempreature);

        // ADC1_Init(0, 2, 7); //PC1
        ADC1->SQR3 &= ~ADC_SQR3_SQ1; // Clear 1st conversion slot
        ADC1->SQR3 |= (11UL & 0x1F);
        light_reading = Read_ADC1();
        light_analog = light_reading / 4095.0 * VREF;

        // ADC1_Init(0, 3, 7); //PC2
        ADC1->SQR3 &= ~ADC_SQR3_SQ1; // Clear 1st conversion slot
        ADC1->SQR3 |= (12UL & 0x1F);
        humidity_reading = Read_ADC1() / 4095.0 * VREF;
        rh = (humidity_reading / VS - 0.1515) / 0.00636;
        rh = round_to_one_decimal(rh);
        rh += 0.2; // calibration

        // conditions all sensors(always evaluated)
        bool t_high = tempreature > TEMP_HIGH;         // check if tempreature is high
        bool t_out = t_high || tempreature < TEMP_LOW; // check if tempreature is out of range
        bool h_high = rh > HUM_HIGH;                   // check if relative humidity is higher than threshhold
        bool h_out = h_high || rh < HUM_LOW;           // check if humidity is out of range
        bool dark = light_analog > DARK_V;             // check if light is dark

        GPIOA->ODR &= ~(0XF << PIN_LED1); // clear all LED pins
        GPIOA->ODR |= 1UL << PIN_LED1;    // Power LED is always ON

        // LED function based on range of inputs
        if (t_high && dark) // check if both tempreature is high and it is dark
            GPIOA->ODR |= 1UL << PIN_LED2;
        if (t_out ^ h_out) // makes sure only one of the two conditions is 1
            GPIOA->ODR |= 1UL << PIN_LED3;
        if (t_high && h_high) // check if both tempreature is high and humidity is high
            GPIOA->ODR |= 1UL << PIN_LED4;

        mode = ((is_button_pressed(12) ? 0X10 : 0x00) | (is_button_pressed(11) ? 0x01 : 0x00));

        lcd_goto(0, 0);

        if (mode == 0x01)
        { // humidity
            lcd_puts("Humidity: ");
            lcd_putf(rh + 0.05, 1); // adding 0.05 to fix float storage and lcd_putf() truncation
            lcd_puts("%   ");
            status = h_high ? "High" : (h_out ? "Low" : "Normal");
            out = h_out;
        }
        else if (mode == 0x10)
        { // light
            lcd_puts("Light: ");
            lcd_putf(light_analog + 0.005, 2);
            lcd_puts(" V   ");
            status = dark ? "Dark" : "Bright";
            out = 0; // no buzzer setting for light
        }
        else
        { // tempreature in C or F; mode 00 or 11
            lcd_puts("Temp: ");
            if (mode == 0x11)
            { // tempreature in F, with both buttons pressed
                lcd_putf(temp_in_fehrenhit(tempreature) + 0.05, 1);
                lcd_putc((char)0xDF);
                lcd_puts("F ");
            }
            else
            { // tempreature in C, when neither of the buttons pressed
                lcd_putf(tempreature + 0.05, 1);
                lcd_putc((char)0xDF);
                lcd_puts("C ");
            }
            status = t_high ? "High" : (t_out ? "Low" : "Normal");
            out = t_out;
        }

        // LCD Line 2 for status
        lcd_goto(1, 0);
        lcd_puts(status);
        lcd_puts(" "); // used instead of clear() to reduce delay

        if (out) // sound buzzer if the parameter on the LCD is out-of-range
            GPIOA->ODR |= (1UL << PIN_BUZZER);
        else
            GPIOA->ODR &= ~(1UL << PIN_BUZZER);
    }
}