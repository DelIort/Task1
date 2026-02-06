#pragma once
#include "SPIInterface.cpp"
#include <iostream>
#include <iomanip>
/**
 * @class SPIMaster
 * @brief Класс для ведущего устройства (Master) SPI интерфейса.
 * Отвечает за управление SPI шиной, инициализацию параметров связи,
 * управление сигналом Chip Select и передачу данных подключенным ведомым устройствам.
 * Реализует абстрактный интерфейс SPIInterface.
 */
class SPIMaster : public SPIInterface {
private:
    uint32_t clockFrequency;   // Частота тактового сигнала SCLK в Гц.
    uint8_t spiMode;           // Режим SPI (0-3), определяющий CPOL и CPHA.
    bool chipSelectState;      // Текущее состояние линии Chip Select.
    bool busy;                 // Флаг занятости интерфейса.
    std::shared_ptr<SPIInterface> connectedSlave; // Указатель на подключенное ведомое устройство.

public:
    /**
     * @brief Конструктор по умолчанию.
     * Инициализирует SPI Master со значениями по умолчанию:
     * - Частота: 1 МГц
     * - Режим: 0
     * - Chip Select: неактивен (false)
     * - Состояние: не занят
     */
    SPIMaster() : clockFrequency(1000000), spiMode(0), chipSelectState(false), busy(false) {}
    /**
     * @brief Подключение ведомого устройства к шине SPI.
     * @param slave Умный указатель на объект, реализующий SPIInterface.
     */
    void connectSlave(std::shared_ptr<SPIInterface> slave) {
        connectedSlave = slave;
    }
    /**
     * @brief Инициализация SPI интерфейса с заданными параметрами.
     * @param freq Тактовая частота SCLK в Герцах.
     * @param mode Режим SPI (0-3). По умолчанию 0.
     */
    void init(uint32_t freq, uint8_t mode = 0) override {
        clockFrequency = freq;
        setMode(mode);
        std::cout << "[Master] Initialized: " << freq / 1000 << " kHz, mode " << (int)mode << std::endl;
    }
    /**
     * @brief Выполнение передачи данных по SPI (полный дуплекс).
     * Отправляет данные подключенному ведомому устройству и возвращает полученный ответ.
     * Перед вызовом необходимо активировать линию Chip Select.
     * @param data Массив байтов для передачи.
     * @return Массив байтов, полученных от ведомого устройства.
     * @warning Метод устанавливает флаг busy на время выполнения передачи.
     * @note Выводит отладочную информацию о передаваемых и принимаемых данных.
     */
    std::vector<uint8_t> transfer(const std::vector<uint8_t>& data) override {
        busy = true;
        if (!chipSelectState) {
            std::cout << "[Master] Error: CS not active!" << std::endl;
            busy = false;
            return {};
        }
        if (!connectedSlave) {
            std::cout << "[Master] Error: No Subnode connected!" << std::endl;
            busy = false;
            return {};
        }
        // Показать переданные данные
        std::cout << "[Master] TX: ";
        for (auto byte : data) {
            std::cout << "0x" << std::hex << std::setw(2) << std::setfill('0')
                << (int)byte << " ";
        }
        std::cout << std::dec << std::endl;
        // Отправить ведомому устройству
        auto response = connectedSlave->transfer(data);
        // Показать полученные данные
        if (!response.empty()) {
            std::cout << "[Master] RX: ";
            for (auto byte : response) {
                std::cout << "0x" << std::hex << std::setw(2) << std::setfill('0')
                    << (int)byte << " ";
            }
            std::cout << std::dec << std::endl;
        }
        busy = false;
        return response;
    }
    /**
     * @brief Управление сигналом Chip Select (выбор ведомого устройства).
     * Устанавливает состояние линии CS для текущего Master-устройства и транслирует его
     * подключенному ведомому устройству.
     * @param state Состояние линии: true - активен (низкий уровень), false - неактивен (высокий уровень).
     */
    void setChipSelect(bool state) override {
        chipSelectState = state;
        if (connectedSlave) {
            connectedSlave->setChipSelect(state);
        }
        std::cout << "[Master] CS: " << (state ? "active (low)" : "inactive (high)") << std::endl;
    }
    /**
     * @brief Проверка занятости интерфейса.
     * @return true если интерфейс занят выполнением передачи, иначе false.
     */
    bool isBusy() const override { return busy; }
    /**
     * @brief Установка режима работы SPI.
     * Режим определяет полярность тактового сигнала (CPOL) и фазу (CPHA).
     * Допустимые значения: 0, 1, 2, 3.
     * @param mode Режим SPI (0-3).
     */
    void setMode(uint8_t mode) override {
        if (mode < 4) {
            spiMode = mode;
            std::cout << "[Master] SPI mode set: " << (int)mode << std::endl;
        }
    }
    /**
     * @brief Получение текущей тактовой частоты SPI.
     * @return Тактовая частота в Герцах.
     */
    uint32_t getClockFrequency() const override {
        return clockFrequency;
    }
    /* Узнать режим включенный SPI*/
    virtual uint8_t getMode() const override {
        return spiMode;
    }
    /* Проверить связь с ведомым устройством */
    virtual bool isChipSelectActive() const override {
        return chipSelectState;
    }
};