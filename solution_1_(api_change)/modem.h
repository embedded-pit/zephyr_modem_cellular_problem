#ifndef _INCLUDE_MODEM_H_
#define _INCLUDE_MODEM_H_

#include <zephyr/types.h>
#include <zephyr/modem/backend/uart.h>
#include <zephyr/modem/chat.h>
#include <zephyr/modem/cmux.h>
#include <zephyr/drivers/cellular.h>
#include <zephyr/modem/chat.h>

/**
 * @brief Получить IMEI, model ID, название производителя.
 *
 * @param dev  Ссылка на устройство.
 */
void get_modem_info(const struct device *dev);

/**
 * @brief Получить мощность сигнала (дБм).
 *
 * @param dev  Ссылка на устройство.
 */
void check_signal_strength(const struct device *dev);

/**
 * @brief Получить информацию о регистрации для выбранной технологии сотовой связи.
 *
 * @param dev  Ссылка на устройство.
 * @param technology  Технология сотовой связи.
 */
void get_registration_status(const struct device *dev, enum cellular_access_technology technology);


/**
 * @brief Настройка модема для работы с SMS.
 * @note Выбранное хранилище - модем, сообщения отправляются в текстовом формате
 * @param chat  Ссылка на чат.
 * @return Код ошибки.
 *   0 - Операция выполнена успешно.
 *   Прочие коды связаны с драйвером модема.
 */
int setup_sms(struct modem_chat *chat);

/**
 * @brief Получение количества смс в хранилище.
 * @param chat  Ссылка на чат.
 * @param messages_count  Количество сообщений.
 * @return Код ошибки.
 *   0 - Операция выполнена успешно.
 *   Прочие коды связаны с драйвером модема.
 */
int get_sms_count(struct modem_chat *chat, uint8_t *messages_count);

/**
 * @brief Отправить SMS.
 *
 * @param chat  Ссылка на чат.
 * @param phone_number Номер телефона.
 * @param message Сообщение.
 * @return Код ошибки.
 *   0 - Операция выполнена успешно.
 * - EINVAL - Некорректный переданный параметр.
 *   Прочие коды связаны с драйвером модема.
 */
int send_sms(struct modem_chat *chat, const char *phone_number, const char *message);

/**
 * @brief Считать SMS с указанным индексом в буфер.
 *
 * @param chat  Ссылка на чат.
 * @param idx  Порядковый номер сообщения (1..180 для модема, 1..15 для сим-карты).
 * @param sms_buf Буфер для хранения сообщения.
 * @param len Длина буфера.
 * @return Код ошибки.
 *   0 - Операция выполнена успешно.
 * - EINVAL - Некорректный переданный параметр.
 *   Прочие коды связаны с драйвером модема.
 */
int read_sms(struct modem_chat *chat, char *idx, char *sms_buf, size_t sms_buf_size);

//int read_unread_sms(struct modem_chat *chat, char *sms_buf, size_t sms_buf_size); // not working, can't be done with cellular driver

/**
 * @brief Удалить все SMS из текущего хранилища.
 *
 * @param chat  Ссылка на чат.
 * @return Код ошибки.
 *   0 - Операция выполнена успешно.
 *   Прочие коды связаны с драйвером модема.
 */
int delete_all_sms(struct modem_chat *chat);

/**
 * @brief Удалить все прочитанные SMS из текущего хранилища.
 *
 * @param chat  Ссылка на чат.
 * @return Код ошибки.
 *   0 - Операция выполнена успешно.
 *   Прочие коды связаны с драйвером модема.
 */
int delete_all_read_sms(struct modem_chat *chat);

#endif