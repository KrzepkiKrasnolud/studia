#include "lpc17xx_pinsel.h"
#include "lpc17xx_gpio.h"
#include "lpc17xx_dac.h"
#include "lpc17xx_ssp.h"
#include "lpc17xx_timer.h"
#include "lpc17xx_uart.h"
#include "diskio.h"
#include "ff.h"
#include "joystick.h"
#include "oled.h"
#include "rotary.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

#define WAV_HEADER_SIZE  UINT16_C(44)
#define SAMPLE_RATE      UINT16_C(16000)
#define DISK_DELAY       (SAMPLE_RATE / UINT16_C(100))
#define BUF_SIZE         UINT16_C(8192)
#define BUF_HALF         (BUF_SIZE / UINT16_C(2))
#define MAX_SONGS        UINT8_C(6)
#define MAX_FILE_LEN     UINT8_C(13)
#define TITLE_HEIGHT     UINT8_C(10)

typedef enum {
  START,
  PLAY,
  WAIT
} play_state;

typedef enum {
    false = 0,
    true = 1
} bool;

volatile bool play = false;
volatile uint16_t curr_byte = 0;
static uint8_t buffer[BUF_SIZE] = {0}; // nie może być volatile dla f_read
static uint8_t filenames[MAX_SONGS][MAX_FILE_LEN];
static FATFS Fatfs;
static uint8_t selector_pos = 0; // pozycja zaznaczenia
static uint8_t pos = 0; // pozycja odtwarzanej piosenki
static UINT bytesRead;
static DSTATUS stat;
static FRESULT result;
static DIR dir;
static FILINFO Finfo;
static FIL file;
static play_state state = WAIT;
static play_state pause = PLAY;
static uint8_t songs = 0;
static uint16_t write_half = 0;
static uint16_t wait_idx = 0;
static uint8_t just_paused = 0;
static uint8_t joy = 0; // joy = 0 oznacza brak inputu
static uint8_t prev_joy = 0;
static uint8_t btn = 1; // btn = 1 oznacza brak inputu
static uint8_t prev_btn = 1;
static uint8_t volume_switch_state = 0;
static uint8_t uart_buf[64];
static uint8_t uart_str_len;
static uint8_t error = 0;

/*! 
 *  @brief    Obsługuje błąd w trybie DEBUG, wyświetlając informacje o pliku i linii.
 *  @param    file
 *             Wskaźnik na nazwę pliku źródłowego, w którym wystąpił błąd.
 *  @param    line
 *             Numer linii w pliku, w której wystąpił błąd.
 */
void check_failed(uint8_t *file, uint32_t line)
{
    printf("Zle wartosci parametrow: plik %s w linii %lu\r\n", file, line);
    while(true) { };
}

/*! 
 *  @brief    Inicjalizuje interfejs UART (LPC_UART3) do komunikacji szeregowej.
 *  @side effects:
 *            Ustawia funkcje dla pinów P0.0 i P0.1
 */
static void init_uart(void)
{
    PINSEL_CFG_Type PinCfg;
	UART_CFG_Type uartCfg;

	PinCfg.Funcnum = 2;
	PinCfg.Pinnum = 0;
	PinCfg.Portnum = 0;
	PINSEL_ConfigPin(&PinCfg);
	PinCfg.Pinnum = 1;
	PINSEL_ConfigPin(&PinCfg);

	uartCfg.Baud_rate = 115200;
	uartCfg.Databits = UART_DATABIT_8;
	uartCfg.Parity = UART_PARITY_NONE;
	uartCfg.Stopbits = UART_STOPBIT_1;

	UART_Init(LPC_UART3, &uartCfg);
	UART_TxCmd(LPC_UART3, ENABLE);
}

/*! 
 *  @brief    Inicjalizuje SPI i SSP do komunikacji z kartą SD i wyświetlaczem.
 *  @side effects:
 *            Ustawia funkcje dla pinów P0.7, P0.8, P0.9
 *            Funkcja pinu P2.2 powinna zostać domyślna (0)
 */
static void init_ssp(void)
{
    SSP_CFG_Type SSP_ConfigStruct;
	PINSEL_CFG_Type PinCfg;
	/*
	 * inicjalizacja SPI
	 * P0.7 - SCK;
	 * P0.8 - MISO
	 * P0.9 - MOSI
	 * P2.2 - SSEL - domyślnie jako GPIO
	 */
	PinCfg.Funcnum = 2;
	PinCfg.Portnum = 0;
	PinCfg.Pinnum = 7;
	PINSEL_ConfigPin(&PinCfg);
	PinCfg.Pinnum = 8;
	PINSEL_ConfigPin(&PinCfg);
	PinCfg.Pinnum = 9;
	PINSEL_ConfigPin(&PinCfg);

	SSP_ConfigStructInit(&SSP_ConfigStruct);
	SSP_Init(LPC_SSP1, &SSP_ConfigStruct);
	SSP_Cmd(LPC_SSP1, ENABLE);
}

/*! 
 *  @brief    Inicjalizuje przetwornik DAC oraz wzmacniacz do wyjścia audio.
 *  @side effects:
 *            Ustawia kierunek pinów P0.27, P0.28 i P2.13 na wyjście. Ustawia funkcję 2 dla pinu P0.26.
 */
static void init_dac(void) {
    PINSEL_CFG_Type PinCfg;
	/*
	 * inicjalizacja AMP
	 * P0.27 - CLOCK
	 * P0.28 - UP/DN
	 * P2.13 - SHUTDOWN
	 */
	GPIO_SetDir(0, UINT32_C(1) << 27, 1);
    GPIO_SetDir(0, UINT32_C(1) << 28, 1);
	GPIO_SetDir(2, UINT32_C(1) << 13, 1);
	GPIO_ClearValue(0, (UINT32_C(1) << 27) | (UINT32_C(1) << 28));
    GPIO_ClearValue(2, UINT32_C(1) << 13);
	/*
	 * inicjalizacja DAC
	 * P0.26 - AOUT
	 */
	PinCfg.Funcnum = 2;
	PinCfg.Portnum = 0;
	PinCfg.Pinnum = 26;
	PINSEL_ConfigPin(&PinCfg);
	DAC_Init(LPC_DAC);
}

/*! 
 *  @brief    Procedura obsługi przerwań System Tick Timera. Zapewnia odtwarzanie próbki
 *            dźwięku 16000 razy na sekundę i wywoływanie disk_timerproc() co 10 ms.
 *  @side effects:
 *            Zakłada niestandardowy tryb działania System Tick Timera i aktualizuje curr_byte.
 */
void SysTick_Handler(void) {
    static uint32_t c;
    static uint16_t delay = DISK_DELAY;
    if(UINT16_C(0) == --delay) {
        disk_timerproc();
        delay = DISK_DELAY;
    }
    if (true == play) {
        c = ((uint32_t) buffer[curr_byte]) << 2;
        curr_byte = (curr_byte + UINT16_C(1)) % BUF_SIZE;
    }
    else {
        c = 0;
    }
    DAC_UpdateValue(LPC_DAC, c); 
    // przy okazji może zapalić niebieski led (jest na tym samym pinie co AOUT)
	// dioda ze świecącymy ledami niebieskim i zielonym jest niebieskawa
}

/*! 
 *  @brief    Zmienia głośność odtwarzania za pomocą wzmacniacza na podstawie odczytu pokrętła.
 *  @param    rotary_read
 *            Wartość zwrócona przez rotary switch (ROTARY_LEFT lub ROTARY_RIGHT).
 */
static void volume_change(uint8_t rotary_read) {
    if(ROTARY_RIGHT == rotary_read) {
        GPIO_SetValue(0, UINT32_C(1) << 28);
    }
    GPIO_SetValue(0, UINT32_C(1) << 27);
    Timer0_us_Wait(UINT32_C(100));
    GPIO_ClearValue(0, UINT32_C(1) << 27);
    GPIO_ClearValue(0, UINT32_C(1) << 28);
}

/*! 
 *  @brief    Zaznacza utwór o podanym indeksie na liście (czarny tekst na białym tle).
 *  @param    chosen
 *             Indeks utworu (od zera) do zaznaczenia.
 */
void song_select(uint8_t chosen) {
    oled_putString(0, chosen * TITLE_HEIGHT, filenames[chosen], OLED_COLOR_BLACK, OLED_COLOR_WHITE);
}

/*! 
 *  @brief    Usuwa zaznaczenie utworu o podanym indeksie (biały tekst na czarnym tle).
 *  @param    chosen
 *             Indeks utworu (od zera) do odznaczenia.
 */
void song_unselect(uint8_t chosen) {
    oled_putString(0, chosen * TITLE_HEIGHT, filenames[chosen], OLED_COLOR_WHITE, OLED_COLOR_BLACK);
}

/*! 
 *  @brief    Przesuwa pozycję zaznaczenia na następny utwór.
 *  @side effects:
 *            Aktualizuje selector_pos.
 */
void select_next(void) {
    song_unselect(selector_pos);
    if (selector_pos == (songs - UINT8_C(1))) {
        selector_pos = 0;
    }
    else {
        selector_pos++;
    }
    song_select(selector_pos);
}

/*! 
 *  @brief    Przesuwa pozycję zaznaczenia na poprzedni utwór.
 *  @side effects:
 *            Aktualizuje selector_pos.
 */
void select_previous(void) {
    song_unselect(selector_pos);
    if (UINT8_C(0) == selector_pos) {
        selector_pos = songs - UINT8_C(1);
    }
    else {
        selector_pos--;
    }
    song_select(selector_pos);
}

/*! 
 *  @brief    Otwiera i inicjuje odtwarzanie wybranego pliku WAV z karty SD.
 *  @returns  bool
 *            true jeżeli plik został poprawnie otwarty, false w przeciwnym razie.
 *  @side effects:
 *            Zmienia wskaźnik do pliku "file". 
 */
bool play_selected(void) {
    f_close(&file);
    result = f_open(&file, (char*) filenames[selector_pos], FA_READ);
    if (FR_OK == result) {
        f_lseek(&file, WAV_HEADER_SIZE);
        state = START;
        pause = PLAY;
    }
    else {
        return 0;
    }
    return 1;
}

/*! 
 *  @brief    Główna funkcja - inicjalizuje urządzenia peryferyjne i uruchamia pętlę menu oraz odtwarzania.
 *  @returns  int
 *            Zawsze zwraca 0, ale z założenia to nie powinno się wydarzyć.
 *  @side effects:
 *            Uruchamia nieskończoną pętlę, nie zwraca sterowania na zewnątrz.
 */
int main(void) {
    while(true) {
        init_uart();
        init_dac();
        init_ssp();
        joystick_init();
        oled_init(); // przy okazji zapala zielony led (jest na tym samym pinie co Voled-en)
        rotary_init();
        oled_clearScreen(OLED_COLOR_BLACK);
        stat = disk_initialize(0);
        if (UINT8_C(0) != stat) {
            UART_SendString(LPC_UART3, (uint8_t*)"Nie udalo sie zainicjowac karty SD\r\n");
            break;
        }
        result = f_mount(0, &Fatfs);
        if (FR_OK != result) {
            uart_str_len = (uint8_t)sprintf((char*) uart_buf, "Nie udalo sie zamontowac woluminu logicznego 0: %d\r\n", result);
            UART_Send(LPC_UART3, uart_buf, uart_str_len, BLOCKING);
            break;
        }
        result = f_opendir(&dir, "/");
        if (FR_OK != result) {
            uart_str_len = (uint8_t)sprintf((char*) uart_buf, "Nie udalo sie otworzyc /: %d\r\n", result);
            UART_Send(LPC_UART3, uart_buf, uart_str_len, BLOCKING);
            break;
        }
        // zliczanie plików WAV i zapisywanie ich nazw
        while(songs < MAX_SONGS) {
            result = f_readdir(&dir, &Finfo);
            if (!((FR_OK == result) && (*Finfo.fname))) {
                if (UINT8_C(0) == songs) {
                    UART_SendString(LPC_UART3, (uint8_t*)"Nie znaleziono plikow audio na karcie\r\n");
                    error = 1;
                }
                break;
            }
            uint8_t strLen = strnlen(Finfo.fname, sizeof(Finfo.fname));
            if (!strncmp(&Finfo.fname[strLen - UINT8_C(3)], "WAV", (size_t) 3)) {
                if (strncpy((char*) filenames[songs], Finfo.fname, strLen + UINT8_C(1)) != (char*) filenames[songs]) {
                    UART_SendString(LPC_UART3, (uint8_t*)"Nie udalo sie zapisac nazwy piosenki\r\n");
                    error = 1;
                    break;
                }
                // w tym wypadku po prostu wypisuje na ekran
                song_unselect(songs);
                songs++;
            }
        }
        if (true == error) {
            break;
        }
        song_select(UINT8_C(0));
        SysTick_Config(SystemCoreClock / SAMPLE_RATE);
        // pętla główna - wczytywanie danych do bufora i obsługa joysticka, SW3, rotary switch'a
        while(true) {
            Timer0_us_Wait(UINT32_C(10));
            volume_switch_state = rotary_read();
            if(volume_switch_state != ROTARY_WAIT) {
                volume_change(volume_switch_state);
            }
            uint16_t play_half = curr_byte / BUF_HALF;
            if ((START == state) || (play_half != write_half)) {
                // jeśli state != WAIT zapis do połówki bufora, z której aktualnie nie czyta przerwanie
                if (WAIT != state) {
                    f_read(&file, &buffer[write_half * BUF_HALF], (UINT) BUF_HALF, &bytesRead);
                    if (bytesRead < BUF_HALF) {
                        memset(&buffer[write_half * BUF_HALF + bytesRead], 0, (size_t) ((UINT) BUF_HALF - bytesRead));
                        wait_idx = bytesRead;
                        state = WAIT;
                    }
                    write_half ^= UINT16_C(1);
                }
                if (START == state) {
                    state = PLAY;
                    curr_byte = 0;
                    play = true;
                }
                // play_half != write_half oraz state == WAIT znaczy, że wczytano ostatnie 4 kiB z pliku
                if (WAIT == state) {
                    if ((curr_byte % BUF_HALF) > wait_idx) {
                        select_next();
                        if(false == play_selected()) {
                            uart_str_len = (uint8_t)sprintf((char*) uart_buf, "Nie udalo sie otworzyc pliku: %d\r\n", result);
                            UART_Send(LPC_UART3, uart_buf, uart_str_len, BLOCKING);
                            break;
                        }
                    }
                }
            }
            joy = joystick_read();
            btn = ((GPIO_ReadValue(UINT8_C(0)) >> 4) & UINT8_C(1));
            // rejestrowana tylko zmiana stanu joysticka i przycisku
            if ((joy == prev_joy) && (btn == prev_btn)) {
                continue;
            }
            if (joy != prev_joy) {
                prev_joy = joy;
            }
            if (btn != prev_btn) {
                prev_btn = btn;
            }

            if (UINT8_C(0) == btn) {
                if (PLAY == pause) {
                    play = false;
                    pause = WAIT;
                    just_paused = 1;
                }
                if ((WAIT == pause) && (!just_paused)) {
                    play = true;
                    pause = PLAY;
                }
                just_paused = 0;
            }

            if (joy & JOYSTICK_CENTER) {
                if(false == play_selected()) {
                    uart_str_len = (uint8_t)sprintf((char*) uart_buf, "Nie udalo sie otworzyc pliku: %d\r\n", result);
                    UART_Send(LPC_UART3, uart_buf, uart_str_len, BLOCKING);
                    break;
                }
            }

            if (joy & JOYSTICK_DOWN) {
                select_next();
            }

            if ((joy & JOYSTICK_UP) != UINT8_C(0)) {
                select_previous();
            }

            if ((joy & JOYSTICK_LEFT) != UINT8_C(0)) {
                song_unselect(selector_pos);
                if (UINT8_C(0) == pos) {
                    pos = songs - UINT8_C(1);
                    selector_pos = pos;
                }
                else {
                    pos--;
                    selector_pos = pos;
                }
                song_select(selector_pos);
                if(false == play_selected()) {
                    uart_str_len = (uint8_t)sprintf((char*) uart_buf, "Nie udalo sie otworzyc pliku: %d\r\n", result);
                    UART_Send(LPC_UART3, uart_buf, uart_str_len, BLOCKING);
                    break;
                }
            }

            if ((joy & JOYSTICK_RIGHT) != UINT8_C(0)) {
                song_unselect(selector_pos);
                if (pos == (songs - UINT8_C(1))) {
                    pos = 0;
                    selector_pos = pos;
                }
                else {
                    pos++;
                    selector_pos = pos;
                }
                song_select(selector_pos);
                if(false == play_selected()) {
                    uart_str_len = (uint8_t)sprintf((char*) uart_buf, "Nie udalo sie otworzyc pliku: %d\r\n", result);
                    UART_Send(LPC_UART3, uart_buf, uart_str_len, BLOCKING);
                    break;
                }
            }
        }
        break;
    }
    // w razie wystąpienia błędu urządzenie zawiesi się tutaj po wypisaniu błędu na UART
    while(true) { };
}
