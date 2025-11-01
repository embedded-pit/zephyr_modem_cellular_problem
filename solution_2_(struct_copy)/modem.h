#ifndef _INCLUDE_MODEM_H_
#define _INCLUDE_MODEM_H_

#include <zephyr/types.h>
#include <zephyr/modem/backend/uart.h>
#include <zephyr/modem/chat.h>
#include <zephyr/modem/cmux.h>
#include <zephyr/drivers/cellular.h>
#include <zephyr/modem/chat.h>

#define MODEM_CELLULAR_CMUX_MAX_FRAME_SIZE  256
#define MODEM_CELLULAR_UART_BUFFER_SIZES    1024
#define MODEM_CELLULAR_CHAT_BUFFER_SIZES    128

#define MODEM_CELLULAR_DATA_IMEI_LEN		 (16)
#define MODEM_CELLULAR_DATA_MODEL_ID_LEN	 (65)
#define MODEM_CELLULAR_DATA_IMSI_LEN		 (23)
#define MODEM_CELLULAR_DATA_ICCID_LEN		 (22)
#define MODEM_CELLULAR_DATA_MANUFACTURER_LEN (65)
#define MODEM_CELLULAR_DATA_FW_VERSION_LEN	 (65)

enum modem_cellular_event {
		MODEM_CELLULAR_EVENT_RESUME = 0,
		MODEM_CELLULAR_EVENT_SUSPEND,
		MODEM_CELLULAR_EVENT_SCRIPT_SUCCESS,
		MODEM_CELLULAR_EVENT_SCRIPT_FAILED,
		MODEM_CELLULAR_EVENT_CMUX_CONNECTED,
		MODEM_CELLULAR_EVENT_DLCI1_OPENED,
		MODEM_CELLULAR_EVENT_DLCI2_OPENED,
		MODEM_CELLULAR_EVENT_TIMEOUT,
		MODEM_CELLULAR_EVENT_REGISTERED,
		MODEM_CELLULAR_EVENT_DEREGISTERED,
		MODEM_CELLULAR_EVENT_BUS_OPENED,
		MODEM_CELLULAR_EVENT_BUS_CLOSED,
};

enum modem_cellular_state {
		MODEM_CELLULAR_STATE_IDLE = 0,
		MODEM_CELLULAR_STATE_RESET_PULSE,
		MODEM_CELLULAR_STATE_POWER_ON_PULSE,
		MODEM_CELLULAR_STATE_AWAIT_POWER_ON,
		MODEM_CELLULAR_STATE_RUN_INIT_SCRIPT,
		MODEM_CELLULAR_STATE_CONNECT_CMUX,
		MODEM_CELLULAR_STATE_OPEN_DLCI1,
		MODEM_CELLULAR_STATE_OPEN_DLCI2,
		MODEM_CELLULAR_STATE_RUN_DIAL_SCRIPT,
		MODEM_CELLULAR_STATE_AWAIT_REGISTERED,
		MODEM_CELLULAR_STATE_CARRIER_ON,
		MODEM_CELLULAR_STATE_INIT_POWER_OFF,
		MODEM_CELLULAR_STATE_POWER_OFF_PULSE,
		MODEM_CELLULAR_STATE_AWAIT_POWER_OFF,
};

struct modem_cellular_data {
		/* UART backend */
		struct modem_pipe *uart_pipe;
		struct modem_backend_uart uart_backend;
		uint8_t uart_backend_receive_buf[MODEM_CELLULAR_UART_BUFFER_SIZES];
		uint8_t uart_backend_transmit_buf[MODEM_CELLULAR_UART_BUFFER_SIZES];

		/* CMUX */
		struct modem_cmux cmux;
		uint8_t cmux_receive_buf[MODEM_CELLULAR_CMUX_MAX_FRAME_SIZE];
		uint8_t cmux_transmit_buf[2 * MODEM_CELLULAR_CMUX_MAX_FRAME_SIZE];

		struct modem_cmux_dlci dlci1;
		struct modem_cmux_dlci dlci2;
		struct modem_pipe *dlci1_pipe;
		struct modem_pipe *dlci2_pipe;
		uint8_t dlci1_receive_buf[MODEM_CELLULAR_CMUX_MAX_FRAME_SIZE];
		/* DLCI 2 is only used for chat scripts. */
		uint8_t dlci2_receive_buf[MODEM_CELLULAR_CHAT_BUFFER_SIZES];

		/* Modem chat */
		struct modem_chat chat;
		uint8_t chat_receive_buf[MODEM_CELLULAR_CHAT_BUFFER_SIZES];
		uint8_t *chat_delimiter;
		uint8_t *chat_filter;
		uint8_t *chat_argv[32];

		/* Status */
		enum cellular_registration_status registration_status_gsm;
		enum cellular_registration_status registration_status_gprs;
		enum cellular_registration_status registration_status_lte;
		uint8_t rssi;
		uint8_t rsrp;
		uint8_t rsrq;
		uint8_t imei[MODEM_CELLULAR_DATA_IMEI_LEN];
		uint8_t model_id[MODEM_CELLULAR_DATA_MODEL_ID_LEN];
		uint8_t imsi[MODEM_CELLULAR_DATA_IMSI_LEN];
		uint8_t iccid[MODEM_CELLULAR_DATA_ICCID_LEN];
		uint8_t manufacturer[MODEM_CELLULAR_DATA_MANUFACTURER_LEN];
		uint8_t fw_version[MODEM_CELLULAR_DATA_FW_VERSION_LEN];

		/* PPP */
		struct modem_ppp *ppp;

		enum modem_cellular_state state;
		const struct device *dev;
		struct k_work_delayable timeout_work;

		/* Power management */
		struct k_sem suspended_sem;

		/* Event dispatcher */
		struct k_work event_dispatch_work;
		uint8_t event_buf[8];
		struct ring_buf event_rb;
		struct k_mutex event_rb_lock;
};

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