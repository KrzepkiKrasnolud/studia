#define BLOCK_SIZE 128
#define MINUTE 60000
#define TEN_SECONDS 10000
#define PACKET_SIZE_CHECKSUM 132
#define PACKET_SIZE_CRC 133

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

typedef enum { CHECKSUM, CRC } ChecksumType;

DWORD bytesWritten;	// dla funkcji WinAPI
HANDLE port;		// uchwyt do portu COM1
char filename[261];	// maksymalna długość ścieżki w Windows to 260
uint8_t SOH = 0x01;	// Start of Header
uint8_t EOT = 0x04;	// End Of Transmission
uint8_t ACK = 0x06;	// Acknowledge
uint8_t NAK = 0x15;	// Negative Acknowledge
uint8_t CAN = 0x18;	// Cancel
uint8_t C = 'C';	// Character 'C'

HANDLE openPort() {
	// Otwieramy port COM1 z parametrami domyślnymi
	HANDLE port = CreateFileA("COM1", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	DCB dcb;
	GetCommState(port, &dcb);
	dcb.BaudRate = CBR_9600;
	dcb.ByteSize = 8;
	dcb.Parity = NOPARITY;
	dcb.StopBits = ONESTOPBIT;
	SetCommState(port, &dcb);
	return port;
}

bool readByte(uint8_t* byte) {
	DWORD bytesRead;
	// Odczytywanie jednego bajtu z portu COM1
	return ReadFile(port, byte, 1, &bytesRead, NULL) && bytesRead == 1;
}

bool writeBytes(uint8_t* buffer, DWORD length) {
	DWORD bytesWritten;
	// Zapisywanie danej ilości bajtów do portu COM1
	return WriteFile(port, buffer, length, &bytesWritten, NULL) && bytesWritten == length;
}

uint16_t crc16(const uint8_t* data) {
	uint16_t crc = 0;
	// Obliczanie CRC16 dla danych wielkości 128 bajtów
	for (int i = 0; i < BLOCK_SIZE; i++) {
		crc ^= ((uint16_t)data[i]) << 8; // xor 8 najwyższych bitów crc z jednym bajtem danych
		for (int j = 0; j < 8; j++) {
			if (crc & 0x8000) // jeśli najwyższy bit crc jest równy 1
				crc = (crc << 1) ^ 0x1021; // przesunięcie w lewo i xor ze stałą
			else
				crc <<= 1; // tylko przesunięcie w lewo
		}
	}
	return crc;
}

uint8_t checksum(const uint8_t* data, int length) {
	int sum = 0;
	for (int i = 0; i < length; i++) {
		sum += data[i]; // suma wszystkich bajtów
	}
	return (uint8_t)(sum % 256); // suma kontrolna modulo 256
}

bool transmitter(ChecksumType type) {
	FILE* file = fopen(filename, "rb");
	if (!file) {
		puts("Nie mozna otworzyc pliku\n");
		return false;
	}
	DWORD startTime = GetTickCount(); // czas rozpoczęcia transmisji
	uint8_t byte;
	size_t packetSize = (type == CHECKSUM ? PACKET_SIZE_CHECKSUM: PACKET_SIZE_CRC);
	while (true) {
		if (GetTickCount() - startTime > MINUTE) { // timeout po 1 minucie
			puts("Timeout\n");
			fclose(file);
			return false;
		}
		if (readByte(&byte)) {
			if (type == CHECKSUM) { // albo otrzymujemy znak rozpoczęcia transmisji
				if (byte == NAK) { break; }
			}
			else {
				if (byte == 'C') { break; }
			}
		}
	}
	uint8_t seq = 1; // pierwsza grupa pakietów zaczyna od seq = 1
	while (true) {
		uint8_t data[BLOCK_SIZE] = { 0 }; // wypełniamy na początku zerami
		size_t readSize = fread(data, 1, BLOCK_SIZE, file);
		if (readSize == 0) // koniec pliku, gdy przeczytano 0 bajtów
			break;
		uint8_t packet[packetSize];
		// wypełniamy nagłówek pakietu
		packet[0] = SOH; // początek nagłówka
		packet[1] = seq; // numer sekwencyjny
		packet[2] = 0xFF - seq; // dopełnienie numeru sekwencyjnego
		memcpy(&packet[3], data, BLOCK_SIZE); // dane
		if (type == CHECKSUM)
			packet[3 + BLOCK_SIZE] = checksum(data, readSize); // suma kontrolna na końcu
		else {
			uint16_t crc = crc16(data);
			packet[3 + BLOCK_SIZE] = (uint8_t)(crc >> 8); // górne 8 bitów CRC na przedostatniej pozycji
			packet[3 + BLOCK_SIZE + 1] = (uint8_t)(crc & 0xFF); // dolne 8 bitów CRC na ostatniej pozycji
		}
		while (true) {
			writeBytes(packet, packetSize);  // wysyłamy pakiet
			if (readByte(&byte)) { // czekamy na potwierdzenie
				if (byte == ACK) { // odebrano potwierdzenie ACK
					seq++; // numer sekwencyjny += 1 cyklicznie od 0 do 255
					break;
				}
				else if (byte == NAK) { // odebrano negatywne potwierdzenie NAK
					fseek(file, -((long)readSize), SEEK_CUR); // cofamy się o rozmiar pakietu
					break; // zostanie nadany jeszcze raz
				}
			}
		}
	}
	if (!(writeBytes(&EOT, 1) && readByte(&byte))) { // wysyłamy EOT i czekamy na ACK
		fclose(file);
		return false;
	}
	fclose(file);
	return byte == ACK; // sprawdzamy czy odebrano ACK
}

bool receiver(ChecksumType type) {
	FILE* file = fopen(filename, "wb");
	if (!file) {
		puts("Nie mozna otworzyc pliku\n");
		return false;
	}
	DWORD startTime = GetTickCount();
	uint8_t byte;
	size_t packetSize = (type == CHECKSUM ? PACKET_SIZE_CHECKSUM : PACKET_SIZE_CRC);
	DWORD interval = 0;
	while (true) {
		if (GetTickCount() - startTime >= interval) { // co 10 sekund wysyłamy NAK lub C
			if (type == CHECKSUM) {
				writeBytes(&NAK, 1);
			}
			else {
				writeBytes(&C, 1);
			}
			interval += TEN_SECONDS;
		}
		if (readByte(&byte) && (byte == SOH || byte == EOT)) { // odebrano SOH lub EOT
			break;
		}
		if (GetTickCount() - startTime > MINUTE) { // przestajemy wysyłać po 1 minucie
			puts("Timeout\n");
			fclose(file);
			return false;
		}
	}
	uint8_t seq = 1;
	while (byte != EOT) { // dopóki nie odebrano EOT
		uint8_t packet[packetSize];
		packet[0] = byte; // pierwszy bajt pakietu to SOH odebrany w poprzedniej pętli lub na końcu obecnej
		for (int i = 1; i < packetSize; i++) {
			if (!readByte(packet + i)) { // odczytujemy pozostałe bajty
				puts("Blad przy odbiorze pliku\n");
				fclose(file);
				return false;
			}
		}
		// jeśli nagłówek pakietu jest niepoprawny, wysyłamy NAK
		if (packet[0] != SOH || packet[1] != seq || packet[2] != 0xFF - seq) {
			writeBytes(&NAK, 1);
			continue;
		}
		if (type == CHECKSUM) {
			uint8_t sum = checksum(packet + 3, BLOCK_SIZE);
			if (sum != packet[3 + BLOCK_SIZE]) { // jeśli suma kontrolna się nie zgadza, wysyłamy NAK
				writeBytes(&NAK, 1);
				continue;
			}
		}
		else {
			uint16_t crc = crc16(packet + 3); // obliczamy CRC16 dla odebranych danych
			if ((uint8_t)(crc >> 8) != packet[3 + BLOCK_SIZE] || (uint8_t)(crc & 0xFF) != packet[3 + BLOCK_SIZE + 1]) {
				writeBytes(&NAK, 1); // jeśli CRC się nie zgadza, wysyłamy NAK
				continue;
			}
		}
		fwrite(packet + 3, 1, BLOCK_SIZE, file); // zapisujemy dane bez nagłówka i sumy kontrolnej/crc do pliku
		writeBytes(&ACK, 1); // wysyłamy ACK
		seq = (seq % 0xFF) + 1; // numer sekwencyjny += 1 cyklicznie od 1 do 256
		if (!readByte(&byte)) { // czytamy SOH następnego pakietu lub EOT
			puts("Blad przy odbiorze pliku\n");
			fclose(file);
			return false;
		}
	}
	writeBytes(&ACK, 1); // wysyłamy ACK po zakoczeniu odbioru
	fclose(file);
	return true;
}

int main(void) {
	char c1 = 0, c2 = 0;
	while (true) {
		puts("Wybierz czy COM1 bedzie:  nadajnikiem - 1,  odbiornikiem - 2: ");
		c1 = getchar(); // wybór nadajnika lub odbiornika
		getchar(); // pomijamy znak nowej linii
		if (c1 == '1' || c1 == '2') break; // jeśli wybór poprawny, przerywamy pętlę
		puts("\nNiepoprawny wybor");
	}
	while (true) {
		puts("\nPodaj nazwe pliku do zapisu/odczytu: ");
		int res = scanf("%260s", filename); // wczytanie nazwy pliku z limitem 260 znaków
		getchar();
		if (res == 1) break;
		puts("\nNiepoprawna nazwa pliku");
	}
	while (true) {
		puts("\nWybierz wariant:  suma kontrolna - 1,  CRC - 2: ");
		c2 = getchar(); // wybór sumy kontrolnej lub CRC
		if (c2 == '1' || c2 == '2') break;
		puts("\nNiepoprawny wybor");
	}
	port = openPort(); // otwieramy port COM1
	if (port == INVALID_HANDLE_VALUE) {
		puts("\nPort COM1 jest zajety lub niedostepny");
		return 1;
	}
	puts("Rozpoczeto transmisje\n");
	if (c1 == '1') {
		if (c2 == '1') {
			if (!transmitter(CHECKSUM)) { // nadajnik z sumą kontrolną
				puts("Blad przy wysylaniu pliku\n");
			}
		}
		else {
			if (!transmitter(CRC)) { // nadajnik z CRC
				puts("Blad przy wysylaniu pliku\n");
			}
		}
	}
	else {
		if (c2 == '1') {
			if (!receiver(CHECKSUM)) { // odbiornik z sumą kontrolną
				puts("Blad przy odbiorze pliku\n");
			}
		}
		else {
			if (!receiver(CRC)) { // odbiornik z CRC
				puts("Blad przy odbiorze pliku\n");
			}
		}
	}
	CloseHandle(port); // zwalnianie zasobów przed wyjściem
	puts("Zakonczono transmisje");
	return 0;
}
