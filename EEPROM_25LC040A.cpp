#include <iostream>
#include <vector>
#include <cstdint>
#include "SPIInterface.cpp"
#include <iomanip>
#include <time.h>
//#include <windows.h>
#include "SpiMaster.cpp"

/**
 * @enum EEPROM_Commands
 * @brief Команды для EEPROM 25LC040A
 * упрощенный вид (hex)
 * Список команд, согласно официальной документации Microchip для микросхемы 25LC040A.
 * Все команды передаются по интерфейсу SPI.
 */
enum EEPROM_Commands {
    CMD_READ = 0x03,    // Чтение данных из памяти 
    CMD_WRITE = 0x02,   // Запись данных в память 
    CMD_READ1 = 0x0A,   // Чтение данных из памяти (большие адреса (бит А8 = 1)) 
    CMD_WRITE1= 0x0B,   // Запись данных в память (большие адреса) 
    CMD_WREN = 0x06,    // Разрешение операции записи (Write Enable) 
    CMD_WRDI = 0x04,    // Запрет операции записи (Write Disable) 
    CMD_RDSR = 0x05,    // Чтение статус-регистра (Read Status Register) 
    CMD_WRSR = 0x01     // Запись в статус-регистр (Write Status Register) 
};

// Команды в битовом виде 
enum Bit_Command {
    READ = 0b00000011,  // Read data from memory array beginning at selected address
    WRITE = 0b00000010, // Write data to memory array beginning at selected address
    READ1 = 0b00001011,  // for large addresses (А8 = 1) for documentation
    WRITE1 = 0b00001010, // for large addresses (А8 = 1) 
    WRDI = 0b00000100,  // Reset the write enable latch(disable write operations)
    WREN = 0b00000110,  // Set the write enable latch(enable write operations)
    RDSR = 0b00000101,  // Read STATUS register
    WRSR = 0b00000001  // Write STATUS register
};

// Задержка в НАНОсекундах после каждого действия
enum EEPROM_Commands_Delay {
    CMD_READ_Delay = 0,    
    CMD_WRITE_Delay = 5,   
    CMD_WREN_Delay = 0,    
    CMD_WRDI_Delay = 0,    
    CMD_RDSR_Delay = 0,    
    CMD_WRSR_Delay = 5
};

/**
 * @class EEPROM_25LC040A
 * @brief Класс эмулирует поведение микросхемы EEPROM 25LC040A от Microchip
 * с последовательным интерфейсом SPI.
 * Микросхема имеет объем памяти 512 байт (4096 бит).
 */
class EEPROM_25LC040A : public SPIInterface {

public:
    uint32_t clockFrequency; // Тактовая частота SPI интерфейса
    uint8_t spiMode;         // Режим работы SPI [0-3] 
    bool chipSelected;       // Флаг выбора микросхемы (Chip Select) 
    bool busy;               // Флаг занятости микросхемы 
    bool writeEnabled;       // Флаг разрешения записи 
    uint8_t statusRegister;  // Статус-регистр микросхемы 
    std::vector<uint8_t> memory; // Список, представляющий память EEPROM
    size_t memorySize;       // Размер памяти в байтах
    /**
     * @brief Конструктор класса EEPROM_25LC040A
     * @param size Размер памяти в байтах (по умолчанию 512 байт)
     * Инициализирует память EEPROM состоянием 0xFF (стертое состояние).
     * каждый байт имеет адрес.
     */
    EEPROM_25LC040A(size_t size = 512): clockFrequency(0), spiMode(0), chipSelected(false), busy(false),
        writeEnabled(false), statusRegister(0x00), memorySize(size) {
        // инициализация памяти
        memory.resize(memorySize, 0xFF); // Обнуленное состояние = 0xFF
        std::cout << "[EEPROM] Memory initialized: " << memorySize << " bytes" << std::endl;
    }

    /**
     * @brief Инициализация EEPROM
     * @param freq Тактовая частота SPI интерфейса
     * @param mode Режим SPI (по умолчанию 0)
     * Устанавливает параметры работы SPI интерфейса для микросхемы.
     */
    void init(uint32_t freq, uint8_t mode = 0) override {
        clockFrequency = freq;
        setMode(mode);
        std::cout << "[EEPROM] Ready: " << freq / 1000 << " kHz, mode " << (int)mode << std::endl;
    }

    /**
     * @brief Основной метод передачи данных по SPI
     * @param data Список данных для передачи
     * @return Список данных, полученных от микросхемы
     * Обрабатывает команды SPI и выполняет соответствующие операции:
     * - Чтение данных (CMD_READ)
     * - Запись данных (CMD_WRITE)
     * - Управление разрешением записи (CMD_WREN/CMD_WRDI)
     * - Чтение/запись статус-регистра (CMD_RDSR/CMD_WRSR)
     */
    std::vector<uint8_t> transfer(const std::vector<uint8_t>& data) override {
        if (!chipSelected || data.empty()) {
            return {};
        }
        // Пока чип занят никакой другой запрос кроме поступившего обработан не будет
        busy = true;
        std::vector<uint8_t> response;
        uint8_t command = data[0]; //т.к. команда всегда слудует первой выделяем ее первой из списка
        switch (command) {
            // Прочитать по адресу байт или массив байтов
            case CMD_READ: {
                // Format: CMD_READ + Address(2 bytes) + data bytes
                if (data.size() >= 3) {
                    uint16_t address = (static_cast<uint16_t>(data[1]) << 8) | data[2];
                    // Читает данные, начиная с адреса.
                    for (size_t i = 3; i < data.size(); i++) {
                        if (address < memorySize) {
                            response.push_back(memory[address]);
                            address++; //переход к адресу соседней ячейки
                        }
                        else {
                            response.push_back(0xFF);
                        }
                    }
                }
                break;
            }
            // Записать по адресу байт или массив байтов
            case CMD_WRITE: {
                // Format: CMD_WRITE + Address(2 bytes) + Data
                /*    data[0] = 0x02 (команда WRITE)
                    * data[1] = старший байт адреса (address high byte)
                    * data[2] = младший байт адреса (address low byte)
                    * data[3] = первый байт данных для записи
                    * data[n] = последний байт данных для записи (максимум 16 согласно документации)
                */
                if (data.size() >= 4 && writeEnabled) { //16 байт максимум на 1 "страницу"
                    uint16_t address = (static_cast<uint16_t>(data[1]) << 8) | data[2];
                    //цикл записи пока не кончатся данные
                    for (size_t i = 3; i < data.size(); i++) {
                        if (address < memorySize) {
                            memory[address] = data[i];
                            std::cout << "[EEPROM] Write 0x" << std::hex << std::setw(2)
                                << (int)data[i] << " to address 0x" << std::setw(4)
                                << address << std::dec << std::endl;
                            address++; //генерация адреса для соседней ячейки
                        }
                    }
                    response.push_back(0x00);
                    //Sleep(CMD_WRITE_Delay); 
                }
                else if (!writeEnabled) {
                    std::cout << "[EEPROM] Write disabled! Use WREN first" << std::endl;
                }
                break;
            }
            // Разрешить запись
            case CMD_WREN: {
                writeEnabled = true;
                std::cout << "[EEPROM] Write enabled" << std::endl;
                break;
            }
            // Запретить запись
            case CMD_WRDI: {
                writeEnabled = false;
                std::cout << "[EEPROM] Write disabled" << std::endl;
                break;
            }
            // Прочитать биты из статус регистра
            case CMD_RDSR: {
                response.push_back(statusRegister);
                std::cout << "[EEPROM] Status register read: 0x" << std::hex
                    << (int)statusRegister << std::dec << std::endl;
                break;
            }
            // Записать биты напрямую в статус регистр
            case CMD_WRSR: {
                if (data.size() >= 2 && writeEnabled) {
                    statusRegister = data[1];
                    std::cout << "[EEPROM] Status register set to 0x" << std::hex
                        << (int)statusRegister << std::dec << std::endl;
                    //Sleep(CMD_WRSR_Delay);
                }
                break;
            }
            // Ошибка, неизвестная команда
            default: {
                std::cout << "[EEPROM] Unknown command: 0x"
                    << std::hex << (int)command << std::dec << std::endl;
                break;
            }
        }
        //после отработки устройство не занято и готово принимать новую команду
        busy = false;
        return response; // Ответ идет на Master-устройство
    }

    /**
     * @brief Управление выводом выбора микросхемы (Chip Select)
     * @param state Состояние вывода CS (true - активен, false - неактивен)
     * В реальной микросхеме низкий уровень на выводе CS активирует устройство.
     */
    void setChipSelect(bool state) override {
        chipSelected = state;
        std::cout << "[EEPROM] Chip " << (state ? "selected" : "deselected") << std::endl;
    }

    /**
     * @brief Проверка состояния занятости микросхемы
     * @return true если микросхема занята, false если свободна
     * В реальной EEPROM проверяется бит WIP (Write In Progress) в статус-регистре.
     */
    bool isBusy() const override {
        // In real EEPROM, check WIP flag in status register
        return busy;
    }

    /**
     * @brief Установка режима работы SPI
     * @param mode Режим SPI (0-3)
     * Поддерживаются 2 режима SPI в соответствии с документацией:
     * - Mode 0: CPOL=0, CPHA=0, CLK idle state = low, data sampled on rising edge and shifted on falling edge
     * - Mode 3: CPOL=1, CPHA=1, CLK idle state = high, data sampled on the rising edge and shifted on the falling edge
     * Следующие режимы остаются нетронутыми:
     * - Mode 1: CPOL=0, CPHA=1, CLK idle state = low, data sampled on the falling edge and shifted on the rising edge
     * - Mode 2: CPOL=1, CPHA=0, CLK idle state = high, data sampled on the falling edge and shifted on the rising edge
     */
    void setMode(uint8_t mode) override {
        if (mode == 0 || mode == 3) {
            spiMode = mode;
        }
        else {
            std::cout << "[EEPROM] Warning: 25LC040A supports only modes 0 and 3" << std::endl;
        }
    }

    /**
     * @brief Получение текущей тактовой частоты SPI
     * @return Текущая тактовая частота в герцах
     */
    uint32_t getClockFrequency() const override {
        return clockFrequency;
    }

    virtual uint8_t getMode() const override {
        return spiMode;
    }

    virtual bool isChipSelectActive() const override {
        return true;
    }

    /**
     * @brief Вспомогательный метод - дамп памяти
     * @param start Начальный адрес для дампа (по умолчанию 0)
     * @param length Количество байт для отображения (по умолчанию 16)
     * Выводит содержимое памяти в шестнадцатеричном формате.
     * Полезно для отладки и тестирования работы с памятью.
     */
    void dumpMemory(uint16_t start = 0, uint16_t length = 16) {
        std::cout << "\n[EEPROM] Memory dump (address 0x"
            << std::hex << start << "-0x" << (start + length - 1)
            << "):" << std::dec << std::endl;
        for (uint16_t i = 0; i < length; i++) {
            uint16_t addr = start + i;
            if (addr < memorySize) {
                if (i % 16 == 0) {
                    if (i > 0) std::cout << std::endl;
                    std::cout << "0x" << std::hex << std::setw(4) << std::setfill('0')
                        << addr << ": ";
                }
                std::cout << std::hex << std::setw(2) << std::setfill('0')
                    << (int)memory[addr] << " ";
            }
        }
        std::cout << std::dec << std::endl;
    }
};