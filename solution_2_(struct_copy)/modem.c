#include "modem.h"

#include <stdlib.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(modem_sms, 4);

char phone_number_buf[] = "\"+12345678900\"";

void get_modem_info(const struct device *dev)
{
    char buffer[64];
    int ret;

    ret = cellular_get_modem_info(dev, CELLULAR_MODEM_INFO_IMEI, buffer, sizeof(buffer));
    if (ret < 0) {
        LOG_ERR("Failed to get IMEI: %d", ret);
    } else {
        LOG_INF("Modem IMEI: %s", buffer);
    }

    ret = cellular_get_modem_info(dev, CELLULAR_MODEM_INFO_MODEL_ID, buffer, sizeof(buffer));
    if (ret < 0) {
        LOG_ERR("Failed to get Model ID: %d", ret);
    } else {
        LOG_INF("Modem Model ID: %s", buffer);
    }

    ret = cellular_get_modem_info(dev, CELLULAR_MODEM_INFO_MANUFACTURER, buffer, sizeof(buffer));
    if (ret < 0) {
        LOG_ERR("Failed to get Manufacturer: %d", ret);
    } else {
        LOG_INF("Modem Manufacturer: %s", buffer);
    }
}

void check_signal_strength(const struct device *dev)
{
    int16_t rssi;
    int ret;

    ret = cellular_get_signal(dev, CELLULAR_SIGNAL_RSSI, &rssi);
    if (ret < 0) {
        LOG_ERR("Failed to get RSSI: %d", ret);
    } else {
        LOG_INF("Signal RSSI: %d dBm", rssi);
    }
}

void get_registration_status(const struct device *dev, enum cellular_access_technology technology)
{
    enum cellular_registration_status status;
    int ret;

    ret = cellular_get_registration_status(dev, technology, &status);
    if (ret < 0) {
        LOG_ERR("Failed to get registration status: %d", ret);
    } else {
        switch (status) {
        case CELLULAR_REGISTRATION_REGISTERED_HOME:
            LOG_INF("Registered on home network");
            break;
        case CELLULAR_REGISTRATION_REGISTERED_ROAMING:
            LOG_INF("Registered on roaming network");
            break;
        case CELLULAR_REGISTRATION_SEARCHING:
            LOG_INF("Searching for network");
            break;
        case CELLULAR_REGISTRATION_DENIED:
            LOG_INF("Registration denied");
            break;
        default:
            LOG_INF("Not registered");
            break;
        }
    }
}

// Modem setup
void ok_handler(struct modem_chat *chat, char **argv, uint16_t argc, void *user_data) {
    //LOG_INF("OK response received");
}
MODEM_CHAT_MATCH_DEFINE(ok_match, "OK", "", ok_handler);

MODEM_CHAT_SCRIPT_CMDS_DEFINE(setup_script_cmds,
    MODEM_CHAT_SCRIPT_CMD_RESP("AT", ok_match),  // Check if the modem is responding
    MODEM_CHAT_SCRIPT_CMD_RESP("AT+CMGF=1", ok_match),  // Set SMS mode to text
    //MODEM_CHAT_SCRIPT_CMD_RESP("AT+CPMS=\"ME\",\"ME\",\"ME\"", ok_match), // Check memory storage. SM - sim, ME - modem
    MODEM_CHAT_SCRIPT_CMD_RESP("AT+CNMI=2,1,0,0,0", ok_match)
);
MODEM_CHAT_SCRIPT_DEFINE(setup_script, setup_script_cmds, modem_chat_empty_matches, NULL, 10); // 10 second timeout

int setup_sms(struct modem_chat *chat) {
    int ret = modem_chat_run_script(chat, &setup_script);
	if (ret < 0) {
        LOG_ERR("Failed to setup sms: %d", ret);
    }
    return ret;
}


// Get messages number
static uint8_t messages_count_buf;
static void cpms_handler(struct modem_chat *chat, char **argv, uint16_t argc, void *user_data) {
    if (argc > 0) {
        messages_count_buf = (uint8_t) strtol(argv[2], NULL, 10);
        for (uint16_t i = 0; i < argc; i++) {
            LOG_DBG("Messages count(%d): %s", i, argv[i]);
        } 
    } else {
        LOG_ERR("Unexpected AT+CPMS response format");
    }
}
MODEM_CHAT_MATCH_DEFINE(cpms_match, "+CPMS:", ",", cpms_handler);

MODEM_CHAT_SCRIPT_CMDS_DEFINE(cpms_script_cmds,
    MODEM_CHAT_SCRIPT_CMD_RESP("AT+CPMS?", cpms_match),  // Send AT+CPMS and wait for the response
    MODEM_CHAT_SCRIPT_CMD_RESP("", ok_match)            // Wait for the final OK response
);
MODEM_CHAT_SCRIPT_DEFINE(cpms_script, cpms_script_cmds, modem_chat_empty_matches, NULL, 5);

int get_sms_count(struct modem_chat *chat, uint8_t *messages_count) {
    int ret = modem_chat_run_script(chat, &cpms_script);
    if (ret < 0) {
        LOG_ERR("Failed to run AT+CPMS script: %d", ret);
        return ret;
    }
    *messages_count = messages_count_buf;
    return ret;
}


// Send SMS
static void prompt_handler(struct modem_chat *chat, char **argv, uint16_t argc, void *user_data) {
    //LOG_INF("Modem prompt received ('>') - ready to send SMS body");
}
MODEM_CHAT_MATCH_DEFINE(prompt_match, "> ", "", prompt_handler);

char at_cmd_phone[] = "AT+CMGS=\"+12345678900\"";  // Buffer for AT+CMGS command, number
char at_cmd_message[] = "This is a fake message This is a fake message This is a fake m\x1A";  // Buffer for message content (+Ctrl+Z)
const struct modem_chat_script_chat send_sms_script_cmds[] = {
    MODEM_CHAT_SCRIPT_CMD_RESP("AT", ok_match),  // Check modem readiness
    MODEM_CHAT_SCRIPT_CMD_RESP("AT+CMGF=1", ok_match),  // Set SMS mode to text
    MODEM_CHAT_SCRIPT_CMD_RESP(at_cmd_phone, prompt_match),  // Enter recipient's number, wait for '>' prompt
    MODEM_CHAT_SCRIPT_CMD_RESP(at_cmd_message, ok_match)  // Send message and Ctrl+Z to send
};
MODEM_CHAT_SCRIPT_DEFINE(send_sms_script, send_sms_script_cmds, modem_chat_empty_matches, NULL, 5);

int send_sms(struct modem_chat *chat, const char *phone_number, const char *message) {
    if (!message || !phone_number) {
        LOG_ERR("Invalid message or phone number");
        return -EINVAL;
    }

    if (phone_number[0] == '\0') { // if empty, choose number that sent previous message
        snprintf(at_cmd_phone, sizeof(at_cmd_phone), "AT+CMGS=%s", phone_number_buf);
    } else {
        snprintf(at_cmd_phone, sizeof(at_cmd_phone), "AT+CMGS=\"%s\"", phone_number);
    }
    snprintf(at_cmd_message, sizeof(at_cmd_message), "%s\x1A", message);

    int ret = modem_chat_run_script(chat, &send_sms_script);
	if (ret < 0) {
        LOG_ERR("Failed to send SMS: %d", ret);
    }
    return ret;
}


// Read SMS
static void sms_handler(struct modem_chat *chat, char **argv, uint16_t argc, void *user_data) {
    if (argc == 0) {
        LOG_DBG("No SMS messages found.");
        return;
    }
    LOG_DBG("Received SMS metadata with %d arguments:", argc);
    for (uint16_t i = 0; i < argc; i++) {
        LOG_DBG("Arg[%d]: %s", i, argv[i]); // argv[0]="+CMGR", argv[1]=read_status, argv[2]=phone_number, argv[4]=date, argv[5]=time
    }
    strcpy(phone_number_buf, argv[2]);
}
MODEM_CHAT_MATCH_DEFINE(sms_match, "+CMGR:", ",", sms_handler);

char data_buf[64] = {0};
static void sms_content_handler(struct modem_chat *chat, char **argv, uint16_t argc, void *user_data) {
    LOG_DBG("Received SMS content with %d arguments:", argc);
    for (uint16_t i = 0; i < argc; i++) {
        LOG_DBG("SMS Content[%d]: %s", i, argv[i]);
    }
    strcpy(data_buf, argv[1]);
}
MODEM_CHAT_MATCH_DEFINE(sms_content_match, "", "", sms_content_handler);

char at_cmd_index[] = "AT+CMGR=1\0\0"; 
MODEM_CHAT_SCRIPT_CMDS_DEFINE(read_sms_script_cmds,
    MODEM_CHAT_SCRIPT_CMD_RESP(at_cmd_index, sms_match),  // Read SMS, wait for metadata
    MODEM_CHAT_SCRIPT_CMD_RESP("", sms_content_match),          // Wait for message body
    MODEM_CHAT_SCRIPT_CMD_RESP("", ok_match)                  // Wait for the final OK response
);
MODEM_CHAT_SCRIPT_DEFINE(read_sms_script, read_sms_script_cmds, modem_chat_empty_matches, NULL, 1);

int read_sms(struct modem_chat *chat, char *idx, char *sms_buf, size_t sms_buf_size) {
    if (idx == NULL || sms_buf == NULL || sms_buf_size < 32) return -EINVAL;

    snprintf(at_cmd_index, sizeof(at_cmd_index), "AT+CMGR=%s", idx);

    int ret = modem_chat_run_script(chat, &read_sms_script);
    if (ret < 0) {
        LOG_DBG("Failed to run SMS read script: %d", ret);
        return ret;
    }
    memcpy(sms_buf, data_buf, sms_buf_size);
    return ret;
}

// Delete all messages
MODEM_CHAT_SCRIPT_CMDS_DEFINE(delete_all_sms_script_cmds,
    MODEM_CHAT_SCRIPT_CMD_RESP("AT", ok_match),              // Check modem readiness
    MODEM_CHAT_SCRIPT_CMD_RESP("AT+CMGD=1,4", ok_match)       // Delete all read messages
);
MODEM_CHAT_SCRIPT_DEFINE(delete_all_sms_script, delete_all_sms_script_cmds, modem_chat_empty_matches, NULL, 5);

int delete_all_sms(struct modem_chat *chat) {
    int ret;
    ret = modem_chat_run_script(chat, &delete_all_sms_script);
    if (ret < 0) {
        LOG_ERR("Failed to run delete all SMS script: %d\n", ret);
    }
    return ret;
}

// Delete all read messages
MODEM_CHAT_SCRIPT_CMDS_DEFINE(delete_all_read_sms_script_cmds,
    MODEM_CHAT_SCRIPT_CMD_RESP("AT+CMGD=1,3", ok_match)       // Delete all read messages
);
MODEM_CHAT_SCRIPT_DEFINE(delete_all_read_sms_script, delete_all_read_sms_script_cmds, modem_chat_empty_matches, NULL, 5);

int delete_all_read_sms(struct modem_chat *chat) {
    int ret;
    ret = modem_chat_run_script(chat, &delete_all_read_sms_script);
    if (ret < 0) {
        LOG_ERR("Failed to run delete read SMS script: %d\n", ret);
    }
    return ret;
}