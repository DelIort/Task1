#include "SPIMaster.cpp"
#include "EEPROM_25LC040A.cpp"
#include "NOR_W25Q128JV.cpp"
#include <iostream>
#include <sstream>
#include <vector>
#include <string>
#include <iomanip>


/**
 * @brief Функция для преобразования строки с hex-числами в вектор байтов
 * @param hexStr Строка вида "01 02 AB CD" или "0x01 0x02 0xAB 0xCD"
 * @return Вектор байтов
 */
std::vector<uint8_t> parseHexString(const std::string& hexStr) {
    std::vector<uint8_t> bytes;
    std::stringstream ss(hexStr);
    std::string token;
    while (ss >> token) {
        try {
            // Удаление префикса "0x" если есть
            if (token.substr(0, 2) == "0x") {
                token = token.substr(2);
            }
            // Преобразование hex в число
            uint8_t byte = static_cast<uint8_t>(std::stoul(token, nullptr, 16));
            bytes.push_back(byte);
        }
        catch (const std::exception& e) {
            std::cout << "Conversion error: " << token << std::endl;
        }
    }
    return bytes;
}

/**
 * @brief Вывод последовательности байтов в hex формате
 */
void printHexData(const std::vector<uint8_t>& data, const std::string& prefix = "") {
    if (!data.empty()) {
        std::cout << prefix;
        for (auto byte : data) {
            std::cout << "0x" << std::hex << std::setw(2) << std::setfill('0')
                << static_cast<int>(byte) << " ";
        }
        std::cout << std::dec << std::endl;
    }
}

/**
 * @brief Меню доступных команд
 */
void printMenu() {
    std::cout << "\n=== SPI Device Console ===" << std::endl;
    std::cout << "1.  Select device (CS activation)" << std::endl;
    std::cout << "2.  Deselect device (CS deactivation)" << std::endl;
    std::cout << "3.  Send command/data" << std::endl;
    std::cout << "4.  Read from device (READ command)" << std::endl;
    std::cout << "5.  Write to device (WRITE command)" << std::endl;
    std::cout << "6.  Enable write (WREN)" << std::endl;
    std::cout << "7.  Disable write (WRDI)" << std::endl;
    std::cout << "8.  Read status register (RDSR)" << std::endl;
    std::cout << "9.  Write status register (WRSR)" << std::endl;
    std::cout << "10. Show system status" << std::endl;
    std::cout << "11. Change SPI frequency" << std::endl;
    std::cout << "12. Change SPI mode" << std::endl;
    std::cout << "0.  Exit" << std::endl;
    std::cout << "==========================" << std::endl;
    std::cout << "Select command: ";
}

int main() {
    // Создание мастер-устройства SPI
    auto spiMaster = std::make_shared<SPIMaster>();
    // Создание и подключение ведомого устройства (EEPROM 25LC040A или NOR W25Q128JV)
    auto eeprom = std::make_shared<EEPROM_25LC040A>(); //V1
    //auto eeprom = std::make_shared<NOR_W25Q128JV>(); //V2 //название переменной сохраняется чтобы везде не менять ее в коде
    spiMaster->connectSlave(eeprom);
    // Инициализация SPI с параметрами по умолчанию
    spiMaster->init(1000000, 0); // 1 МГц, режим 0
    bool running = true;
    std::string input;
    // Основной цикл взаимодействия с пользователем
    while (running) {
        printMenu();
        std::getline(std::cin, input);
        try {
            int choice = std::stoi(input);
            switch (choice) {
            case 0: // Выход
                running = false;
                std::cout << "Exiting..." << std::endl;
                break;
            case 1: // Активация Chip Select
                spiMaster->setChipSelect(true);
                std::cout << "Device connected (CS active)" << std::endl;
                break;
            case 2: // Деактивация Chip Select
                spiMaster->setChipSelect(false);
                std::cout << "Device disconnected (CS inactive)" << std::endl;
                break;
            case 3: // Отправка произвольных данных
                if (spiMaster->isBusy()) {
                    std::cout << "Error: SPI interface is busy!" << std::endl;
                    break;
                }
                std::cout << "Enter data to send (hex, space separated): ";
                std::getline(std::cin, input);
                if (!input.empty()) {
                    std::vector<uint8_t> txData = parseHexString(input);
                    if (!txData.empty()) {
                        std::cout << "Transmitting: ";
                        printHexData(txData);
                        std::vector<uint8_t> rxData = spiMaster->transfer(txData);
                        std::cout << "Received: ";
                        printHexData(rxData);
                    }
                }
                break;
            case 4: // Чтение из EEPROM
                std::cout << "Enter address to read (hex, 9-bit): ";
                std::getline(std::cin, input);
                if (!input.empty()) {
                    try {
                        uint16_t address = std::stoul(input, nullptr, 16);
                        // Формирование команды READ с учетом бита A8
                        uint8_t cmd = 0x03; // READ с A8=0
                        if (address & 0x100) {
                            cmd = 0x0B; // READ с A8=1
                        }
                        std::vector<uint8_t> txData = {
                            cmd,
                            static_cast<uint8_t>(address >> 8),
                            static_cast<uint8_t>(address & 0xFF)
                        };
                        // Для чтения обычно нужно отправить еще один байт адреса
                        txData.push_back(0x00);
                        std::cout << "Reading from address 0x" << std::hex << address << std::dec << std::endl;
                        // Формирование ответа от subnode к master
                        std::vector<uint8_t> rxData = spiMaster->transfer(txData);
                        if (rxData.size() >= 4) {
                            // Последний байт - прочитанные данные
                            uint8_t data = rxData[3];
                            std::cout << "Read: 0x" << std::hex << std::setw(2)
                                << static_cast<int>(data) << std::dec << std::endl;
                        }
                        // Display memory dump
                        eeprom->dumpMemory(0x01, 128);
                    }
                    catch (...) {
                        std::cout << "Invalid address format" << std::endl;
                    }
                }
                break;
            case 5: // Запись в EEPROM
                std::cout << "Enter address to write (hex): ";
                std::getline(std::cin, input);
                uint16_t address;
                try {
                    address = std::stoul(input, nullptr, 16);
                }
                catch (...) {
                    std::cout << "Invalid address format" << std::endl;
                    break;
                }
                std::cout << "Enter data to write (hex, one byte): ";
                std::getline(std::cin, input);
                if (!input.empty()) {
                    std::vector<uint8_t> dataBytes = parseHexString(input);
                    if (!dataBytes.empty()) {
                        uint8_t data = dataBytes[0];
                        // Формирование команды WRITE
                        uint8_t cmd = 0x02; // WRITE с битом A8=0
                        if (address & 0x100) {
                            cmd = 0x0A; // WRITE с битом A8=1
                        }
                        // Данные на выходе с subnode 
                        std::vector<uint8_t> txData = {
                            cmd,
                            static_cast<uint8_t>(address >> 8),
                            static_cast<uint8_t>(address & 0xFF),
                            data
                        };
                        // Вывод консоли
                        std::cout << "Writing 0x" << std::hex << std::setw(2)
                            << static_cast<int>(data) << " to address 0x"
                            << address << std::dec << std::endl;
                        // Вход данных на master
                        std::vector<uint8_t> rxData = spiMaster->transfer(txData);
                        std::cout << "Write started. Waiting for completion..." << std::endl;
                    }
                }
                break;
            case 6: // WREN (разрешить запись)
            {
                std::vector<uint8_t> txData = { 0x06 }; 
                spiMaster->transfer(txData);
                std::cout << "Write enabled (WREN sent)" << std::endl;
            }
            break;
            case 7: // WRDI (запретить запись)
            {
                std::vector<uint8_t> txData = { 0x04 }; 
                spiMaster->transfer(txData);
                std::cout << "Write disabled (WRDI sent)" << std::endl;
            }
            break;
            case 8: // RDSR (читать значение из статус регистра)
            {
                std::vector<uint8_t> txData = { 0x05, 0x00 }; // RDSR + data byte
                std::vector<uint8_t> rxData = spiMaster->transfer(txData);

                if (rxData.size() >= 2) {
                    uint8_t status = rxData[1];
                    std::cout << "Status register: 0x" << std::hex << std::setw(2)
                        << static_cast<int>(status) << std::dec << std::endl;
                    std::cout << "  WIP: " << ((status & 0x01) ? "1 (write in progress)" : "0 (ready)") << std::endl;
                    std::cout << "  WEL: " << ((status & 0x02) ? "1 (write enabled)" : "0 (write disabled)") << std::endl;
                }
            }
            break;
            case 9: // WRSR (записать значение в статус регистр)
                std::cout << "Enter new status register value (hex): ";
                std::getline(std::cin, input);
                if (!input.empty()) {
                    std::vector<uint8_t> dataBytes = parseHexString(input);
                    if (!dataBytes.empty()) {
                        uint8_t status = dataBytes[0];
                        std::vector<uint8_t> txData = { 0x01, status }; // WRSR + значение
                        spiMaster->transfer(txData);
                        std::cout << "Status register updated. Waiting for completion..." << std::endl;
                    }
                }
                break;
            case 10: // Показать состояние системы
                std::cout << "=== System Status ===" << std::endl;
                std::cout << "SPI Frequency: " << spiMaster->getClockFrequency() << " Hz" << std::endl;
                std::cout << "SPI Mode: " << static_cast<int>(spiMaster->getMode()) << std::endl;
                std::cout << "CS State: " << (spiMaster->isChipSelectActive() ? "active" : "inactive") << std::endl;
                std::cout << "Busy: " << (spiMaster->isBusy() ? "busy" : "free") << std::endl;
                break;
            case 11: // Изменить частоту SPI
                std::cout << "Enter new frequency (in Hz): ";
                std::getline(std::cin, input);
                if (!input.empty()) {
                    try {
                        uint32_t freq = std::stoul(input);
                        spiMaster->init(freq, spiMaster->getMode());
                        std::cout << "Frequency changed to " << freq << " Hz" << std::endl;
                    }
                    catch (...) {
                        std::cout << "Invalid frequency format" << std::endl;
                    }
                }
                break;
            case 12: // Изменить режим SPI
                std::cout << "Enter new SPI mode (0-3): ";
                std::getline(std::cin, input);
                if (!input.empty()) {
                    try {
                        uint8_t mode = std::stoi(input);
                        if (mode >= 0 && mode <= 3) {
                            spiMaster->setMode(mode);
                            std::cout << "SPI mode changed to " << static_cast<int>(mode) << std::endl;
                        }
                        else {
                            std::cout << "Mode must be between 0 and 3" << std::endl;
                        }
                    }
                    catch (...) {
                        std::cout << "Invalid mode format" << std::endl;
                    }
                }
                break;
            default:
                std::cout << "Unknown command. Please try again." << std::endl;
                break;
            }
        }
        catch (const std::exception& e) {
            std::cout << "Error: " << e.what() << std::endl;
        }
        // Небольшая пауза для удобства чтения
        std::cout << std::endl;
    }
    return 0;
}