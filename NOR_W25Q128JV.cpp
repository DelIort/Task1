#pragma once
#include "SPIInterface.cpp"
#include <vector>
#include <cstdint>
#include <iostream>
#include <iomanip>

 /**
  * @class NOR_W25Q128JV
  * @brief Класс-эмулятор микросхемы NOR Flash W25Q128JV (16 МБ)
  * Особенности NOR Flash (в отличие от EEPROM):
  * - Требует стирания перед записью (сектор/блок)
  * - Большой размер (16 МБ)
  * - 24-битная адресация
  * - Страничная запись (256 байт)
  */
class NOR_W25Q128JV : public SPIInterface {
private:
    // Основные параметры памяти
    static constexpr uint32_t SIZE = 16 * 1024 * 1024;  // общая память (16 мб)
    static constexpr uint32_t PAGE_SIZE = 256;          // Размер "страницы"
    static constexpr uint32_t SECTOR_SIZE = 4096;       // Размер сектора (4 КБ)
    static constexpr uint32_t BLOCK_SIZE = 65536;       // Размер блока (64 КБ)

    // Команды W25Q128JV (основные)
    enum Command : uint8_t {
        WRITE_ENABLE = 0x06,
        WRITE_DISABLE = 0x04,
        READ_STATUS = 0x05,
        PAGE_PROGRAM = 0x02,  // Аналог WRITE в EEPROM
        SECTOR_ERASE = 0x20,
        BLOCK_ERASE = 0xD8,
        CHIP_ERASE = 0xC7,
        READ_DATA = 0x03,     // Аналог READ в EEPROM
        READ_JEDEC_ID = 0x9F
    };

    // Состояние устройства
    std::vector<uint8_t> memory;     // Виртуальная память (16 МБ)
    bool csActive = false;           // Состояние Chip Select
    uint32_t clockFrequency;         // Тактовая частота SPI интерфейса
    uint8_t spiMode;                 // Режим работы SPI [0-3] 
    bool writeEnabled = false;       // Флаг разрешения записи
    bool writeInProgress = false;    // Флаг процесса записи
    uint8_t statusRegister = 0;      // Статус регистр (8 бит)
    uint32_t currentAddress = 0;     // Текущий адрес для операций

public:
    /**
     * @brief Конструктор, инициализирует память
     */
    NOR_W25Q128JV() {
        memory.resize(SIZE, 0xFF);  // Flash стертое состояние = 0xFF
        std::cout << "[NOR Flash] Initialized: " << SIZE / (1024 * 1024) << " MB" << std::endl;
    }

    /**
     * @brief Инициализация SPI интерфейса
     */
    void init(uint32_t freq, uint8_t mode = 0) override {
        std::cout << "[NOR Flash] SPI: " << freq / 1000 << " kHz, mode " << (int)mode << std::endl;
    }

    /**
     * @brief Основной метод передачи данных по SPI
     */
    std::vector<uint8_t> transfer(const std::vector<uint8_t>& data) override {
        if (!csActive || data.empty()) return {};
        // Тело ответа
        std::vector<uint8_t> response;
        uint8_t command = data[0];
        // Выборка для команд
        switch (command) {
            case READ_DATA: {
                // Формат: CMD + 24-бит адрес + data bytes
                if (data.size() >= 4) {
                    // Извлечение 24-битного адреса
                    currentAddress = (data[1] << 16) | (data[2] << 8) | data[3];
                    // Отправка команды и адреса
                    response.push_back(data[0]);
                    response.push_back(data[1]);
                    response.push_back(data[2]);
                    response.push_back(data[3]);
                    // Чтение данных из памяти
                    for (size_t i = 4; i < data.size(); i++) {
                        if (currentAddress < SIZE) {
                            response.push_back(memory[currentAddress++]);
                        }
                        else {
                            response.push_back(0xFF);
                        }
                    }
                }
                break;
            }
            case PAGE_PROGRAM: {
                // Формат: CMD + 24-бит адрес + данные (до 256 байт)
                if (data.size() >= 5 && writeEnabled) {
                    currentAddress = (data[1] << 16) | (data[2] << 8) | data[3];
                    // Ключевое отличие от EEPROM: проверяет, что область стерта
                    for (size_t i = 4; i < data.size(); i++) {
                        if (currentAddress < SIZE) {
                            // В NOR Flash можно писать только 0 в биты (1->0)
                            // Предварительно ячейка должна быть 0xFF
                            memory[currentAddress] &= data[i];
                            currentAddress++;
                        }
                    }
                    // Имитация времени записи страницы
                    writeInProgress = true;
                    statusRegister |= 0x01;  // Установка бита WIP
                    // Вывод в консоли
                    std::cout << "[NOR Flash] Page program started (3ms)" << std::endl;
                }
                break;
            }
            case WRITE_ENABLE: {
                writeEnabled = true;
                statusRegister |= 0x02;  // Установка бита WEL
                std::cout << "[NOR Flash] Write enabled" << std::endl;
                break;
            }
            case WRITE_DISABLE: {
                writeEnabled = false;
                statusRegister &= ~0x02;  // Сброс бита WEL
                std::cout << "[NOR Flash] Write disabled" << std::endl;
                break;
            }
            case READ_STATUS: {
                response.push_back(statusRegister);
                if (writeInProgress) {
                    // Сброс флага WIP после "завершения" записи
                    statusRegister &= ~0x01;
                    writeInProgress = false;
                }
                break;
            }
            case SECTOR_ERASE: {
                // Формат: CMD + 24-бит адрес
                if (data.size() >= 4 && writeEnabled) {
                    uint32_t address = (data[1] << 16) | (data[2] << 8) | data[3];
                    uint32_t sectorStart = address & ~(SECTOR_SIZE - 1);

                    if (sectorStart + SECTOR_SIZE <= SIZE) {
                        std::fill(memory.begin() + sectorStart,
                            memory.begin() + sectorStart + SECTOR_SIZE,
                            0xFF);
                        std::cout << "[NOR Flash] Sector 0x" << std::hex
                            << sectorStart << " erased" << std::dec << std::endl;
                    }
                }
                break;
            }
            case READ_JEDEC_ID: {
                // Возвращает JEDEC ID: Manufacturer, Memory Type, Capacity
                response.push_back(0xEF);  // Winbond
                response.push_back(0x40);  // W25Q128
                response.push_back(0x18);  // 128Mbit
                break;
            }
            default: {
                std::cout << "[NOR Flash] Unknown command: 0x"
                    << std::hex << (int)command << std::dec << std::endl;
                break;
            }
        }

        return response;
    }
    /**
     * @brief Управление сигналом Chip Select
     */
    void setChipSelect(bool state) override {
        csActive = state;
        std::cout << "[NOR Flash] CS " << (state ? "active" : "inactive") << std::endl;
    }
    /**
     * @brief Проверка занятости устройства
     */
    bool isBusy() const override {
        return (statusRegister & 0x01) != 0;  // Проверяем бит WIP
    }
    /**
     * @brief Установка режима SPI
     */
    void setMode(uint8_t mode) override {
        std::cout << "[NOR Flash] Mode set: " << (int)mode << std::endl;
    }
    /**
     * @brief Получение тактовой частоты
     */
    uint32_t getClockFrequency() const override {
        return 1000000;  // 1 MHz по умолчанию
    }
    /**
     * @brief Прямое чтение из памяти (для отладки)
     */
    std::vector<uint8_t> directRead(uint32_t address, uint32_t size) {
        std::vector<uint8_t> data;
        if (address + size <= SIZE) {
            data.assign(memory.begin() + address,
                memory.begin() + address + size);
        }
        return data;
    }
    /**
     * @brief Прямая запись в память (для отладки)
     */
    bool directWrite(uint32_t address, const std::vector<uint8_t>& data) {
        // В отличие от EEPROM, проверяет что область стерта
        for (uint32_t i = 0; i < data.size(); i++) {
            uint32_t addr = address + i;
            if (addr < SIZE) {
                if (memory[addr] != 0xFF) {
                    std::cout << "[NOR Flash] Error: Address 0x" << std::hex
                        << addr << " not erased (0x" << (int)memory[addr]
                        << ")" << std::dec << std::endl;
                    return false;
                }
                memory[addr] = data[i];
            }
        }
        return true;
    }
    /**
     * @brief Стереть сектор
     */
    bool eraseSector(uint32_t address) {
        uint32_t sectorStart = address & ~(SECTOR_SIZE - 1);
        if (sectorStart + SECTOR_SIZE <= SIZE) {
            std::fill(memory.begin() + sectorStart,
                memory.begin() + sectorStart + SECTOR_SIZE, 0xFF);
            return true;
        }
        return false;
    }
    /**
     * @brief Вывод дампа памяти
     */
    void dumpMemory(uint32_t start = 0, uint32_t length = 64) {
        std::cout << "\n[NOR Flash] Memory dump 0x" << std::hex << start
            << "-0x" << start + length << ":\n";
        // т.к. адресация постраничная то i инкрементируется на 16
        for (uint32_t i = 0; i < length; i += 16) {
            std::cout << "0x" << std::hex << std::setw(6) << std::setfill('0')
                << start + i << ": ";
            // подцикл для каждого байта внути страницы
            for (uint32_t j = 0; j < 16 && i + j < length; j++) {
                std::cout << std::hex << std::setw(2) << std::setfill('0')
                    << (int)memory[start + i + j] << " ";
            }
            std::cout << std::dec << std::endl;
        }
    }
    // Дополнительные методы, специфичные для Flash (отсутствующие в EEPROM)
    /**
     * @brief Проверить, стерта ли область памяти
     */
    bool isErased(uint32_t address, uint32_t size) const {
        for (uint32_t i = 0; i < size; i++) {
            if (address + i >= SIZE) return false;
            if (memory[address + i] != 0xFF) return false;
        }
        return true;
    }
    /**
     * @brief Получить размер сектора
     */
    uint32_t getSectorSize() const { return SECTOR_SIZE; }

    /**
     * @brief Получить общий размер памяти
     */
    uint32_t getSize() const { return SIZE; }
    // Получить установленный режим SPI
    virtual uint8_t getMode() const override {
        return spiMode;
    }
    // Узнать активен ли чип
    virtual bool isChipSelectActive() const override {
        return csActive;
    }
};