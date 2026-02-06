#pragma once
#include <cstdint>
#include <vector>

/**
 * @class SPIInterface
 * @brief Абстрактный интерфейс для устройств с поддержкой SPI.
 * Определяет общий контракт для реализации как ведущих (Master),
 * так и ведомых (Subnode) устройств шины SPI.
 */
class SPIInterface {
public:
    virtual ~SPIInterface() = default;
    /**
     * @brief Инициализация SPI интерфейса с заданными параметрами.
     * @param clockFrequency Тактовая частота SCLK в Герцах.
     * @param mode Режим SPI (0-3), определяющий CPOL и CPHA. По умолчанию 0.
     */
    virtual void init(uint32_t clockFrequency, uint8_t mode = 0) = 0;
    /**
     * @brief Выполнение передачи данных по SPI (полный дуплекс).
     * Метод должен быть реализован для одновременной передачи и приема данных.
     * Фактически заменяет инициализацию MOSI-MISO/SDI-SDO
     * Размер пересылаемых данных должен соответствовать размеру принятых данных.
     * @param data Массив байтов для передачи.
     * @return Массив байтов, полученных во время передачи.
     */
    virtual std::vector<uint8_t> transfer(const std::vector<uint8_t>& data) = 0;
    /**
     * @brief Управление сигналом Chip Select (выбор устройства).
     * Для основного устройства - управление линией CS.
     * Для ведомого устройства - реакция на изменение состояния CS.
     * @param state Состояние линии: true - активен (низкий уровень), false - неактивен (высокий уровень).
     */
    virtual void setChipSelect(bool state) = 0;
    /**
     * @brief Получение статуса занятости интерфейса.
     * @return true если устройство занято и не может принимать команды, иначе false.
     */
    virtual bool isBusy() const = 0;
    /**
     * @brief Настройка режима SPI (CPOL, CPHA).
     * Режимы SPI:
     * - Режим 0: CPOL=0, CPHA=0
     * - Режим 1: CPOL=0, CPHA=1
     * - Режим 2: CPOL=1, CPHA=0
     * - Режим 3: CPOL=1, CPHA=1
     * @param mode Режим SPI (0-3).
     */
    virtual void setMode(uint8_t mode) = 0;
    /**
     * @brief Получение текущей тактовой частоты.
     * @return Тактовая частота SCLK в Герцах.
     */
    virtual uint32_t getClockFrequency() const = 0;
    /* Узнать какой режим был установлен */
    virtual uint8_t getMode() const = 0;
    /* Проверить связь с ведомым устройством */
    virtual bool isChipSelectActive() const = 0;
};