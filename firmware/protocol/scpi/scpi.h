/*
 * Compact SCPI core.
 *
 * Behaves like the BTDL instruments (IEEE 488.2 common commands, SCPI error
 * queue and status model, same response format), but is a new implementation
 * in C with integer arithmetic only. Numbers are fixed-point: the caller says
 * how many decimals it wants, e.g. 3 to get a value in milli-units.
 *
 * Program messages end with Line Feed; Carriage Return is ignored. Several
 * commands can share a line, separated by ';'. The answers of all queries in
 * one line are sent as one response line, separated by ';'.
 *
 * This module has no hardware access. The firmware (or a host test) provides
 * the hooks at the end of this file.
 */
#ifndef SCPI_H
#define SCPI_H

#include <stdint.h>

#define SCPI_LINE_SIZE        80u   /* longest program message, incl. NUL */
#define SCPI_MAX_PARAMS       4u
#define SCPI_ERROR_QUEUE_SIZE 8u
#define SCPI_IDLE_FLUSH_MS    500u  /* drop an unterminated line after this */

/* ---- Error codes (SCPI-1999 Vol. 2, chapter 21) -------------------------- */

#define SCPI_ERR_NONE               0
#define SCPI_ERR_INVALID_CHAR       (-101)
#define SCPI_ERR_SYNTAX             (-102)
#define SCPI_ERR_INVALID_SEPARATOR  (-103)
#define SCPI_ERR_DATA_TYPE          (-104)
#define SCPI_ERR_PARAM_NOT_ALLOWED  (-108)
#define SCPI_ERR_MISSING_PARAM      (-109)
#define SCPI_ERR_HEADER_SEPARATOR   (-111)
#define SCPI_ERR_MNEMONIC_TOO_LONG  (-112)
#define SCPI_ERR_UNDEFINED_HEADER   (-113)
#define SCPI_ERR_NUMERIC_DATA       (-120)
#define SCPI_ERR_INVALID_STRING     (-151)
#define SCPI_ERR_INVALID_EXPRESSION (-171)
#define SCPI_ERR_SETTINGS_CONFLICT  (-221)
#define SCPI_ERR_DATA_OUT_OF_RANGE  (-222)
#define SCPI_ERR_ILLEGAL_PARAM      (-224)
#define SCPI_ERR_HARDWARE_MISSING   (-241)
#define SCPI_ERR_DEVICE_SPECIFIC    (-300)
#define SCPI_ERR_SAVE_RECALL_LOST   (-314)
#define SCPI_ERR_QUEUE_OVERFLOW     (-350)
#define SCPI_ERR_INPUT_OVERRUN      (-363)
#define SCPI_ERR_QUERY_UNTERMINATED (-420)

/* ---- Status model -------------------------------------------------------- */

/* Event Status Register */
#define SCPI_ESR_OPC        0x01u
#define SCPI_ESR_QUERY_ERR  0x04u   /* -400..-499 */
#define SCPI_ESR_DEVICE_ERR 0x08u   /* -300..-399 and positive codes */
#define SCPI_ESR_EXEC_ERR   0x10u   /* -200..-299 */
#define SCPI_ESR_CMD_ERR    0x20u   /* -100..-199 */
#define SCPI_ESR_PON        0x80u

/* Status Byte */
#define SCPI_STB_EAV        0x04u   /* error queue not empty */
#define SCPI_STB_QUES       0x08u
#define SCPI_STB_MAV        0x10u   /* never set: responses are sent at once */
#define SCPI_STB_ESB        0x20u
#define SCPI_STB_MSS        0x40u
#define SCPI_STB_OPER       0x80u

#define SCPI_STATUS_MASK    0x7FFFu /* bit 15 of SCPI registers reads 0 */

typedef struct {
    uint16_t condition;
    uint16_t event;
    uint16_t enable;
    uint16_t ptr;                   /* positive transition filter */
    uint16_t ntr;                   /* negative transition filter */
} scpi_reg_t;

extern scpi_reg_t scpi_oper;        /* STATus:OPERation */
extern scpi_reg_t scpi_ques;        /* STATus:QUEStionable */

void scpi_push_error(int16_t code, const char *text);
uint8_t scpi_error_count(void);
/* Oldest error, or 0 with "No error" when the queue is empty. */
int16_t scpi_pop_error(const char **text);
void scpi_clear_status(void);       /* *CLS */
void scpi_preset_status(void);      /* STATus:PRESet */
void scpi_status_power_on(void);
void scpi_set_condition(scpi_reg_t *reg, uint16_t condition);
uint8_t scpi_status_byte(void);
void scpi_raise_event(uint8_t esr_bits);

extern uint8_t scpi_esr;
extern uint8_t scpi_ese;
extern uint8_t scpi_sre;

/* ---- Commands ------------------------------------------------------------ */

typedef struct {
    char *text;                     /* NUL-terminated, quotes removed */
    uint8_t is_string;
} scpi_param_t;

typedef struct {
    scpi_param_t p[SCPI_MAX_PARAMS];
    uint8_t count;
} scpi_params_t;

typedef void (*scpi_handler_t)(const scpi_params_t *params, uint8_t arg);

/*
 * One command. `pattern` uses the SCPI notation: upper case is the short
 * form, optional nodes in brackets, a trailing '?' for queries, e.g.
 * "SYSTem:ERRor[:NEXT]?". Common commands start with '*'. `arg` is passed to
 * the handler, so one handler can serve several commands.
 */
typedef struct {
    const char *pattern;
    scpi_handler_t handler;
    uint8_t min_params;
    uint8_t max_params;
    uint8_t arg;
} scpi_command_t;

/* ---- Core ---------------------------------------------------------------- */

void scpi_init(void);
/* Feed one received byte. A complete line is executed at once. */
void scpi_feed(char c);
/* Call from the main loop. Drops an unterminated line after an idle time. */
void scpi_poll(uint32_t now_ms);
/* Execute one program message (without the Line Feed). Modifies `line`. */
void scpi_execute(char *line);

/* ---- Response data (for handlers) --------------------------------------- */

void scpi_out_char(char c);
void scpi_out_str(const char *s);
void scpi_out_int(int32_t v);
/* Fixed-point: scpi_out_fixed(12345, 3) prints 12.345. */
void scpi_out_fixed(int32_t v, uint8_t decimals);

/* ---- Parameter parsing (for handlers) ----------------------------------- *
 * Each function queues the matching SCPI error itself and returns 0 on
 * failure, so a handler only has to return.
 */

/*
 * Decimal number (NRf, e.g. 1, -2.5, 1.2E3) or #H/#Q/#B integer, scaled by
 * 10^decimals and rounded half away from zero. The result must lie within
 * [min, max], otherwise -222. Also accepts MINimum and MAXimum.
 */
uint8_t scpi_param_number(const scpi_param_t *p, uint8_t decimals,
                          int32_t min, int32_t max, int32_t *out);
/* ON, OFF or a number (0 = off, otherwise on). */
uint8_t scpi_param_bool(const scpi_param_t *p, uint8_t *out);
/*
 * One mnemonic from `choices`, written in SCPI notation ("IMMediate"); the
 * index is stored in *out. Fails with -104 or -224.
 */
uint8_t scpi_param_choice(const scpi_param_t *p, const char *const *choices,
                          uint8_t count, uint8_t *out);
/* Case-insensitive match of `text` against a pattern node ("MINimum"). */
uint8_t scpi_match_mnemonic(const char *text, const char *pattern);

/* ---- Tables and hooks provided elsewhere -------------------------------- */

extern const scpi_command_t scpi_common_commands[];
extern const uint8_t scpi_common_command_count;

/* Provided by the device (scpi_device.c, or the host test). */
extern const scpi_command_t scpi_device_commands[];
extern const uint8_t scpi_device_command_count;
extern const char scpi_idn[];       /* "manufacturer,model,serial,version" */
void scpi_device_reset(void);       /* *RST: device settings to reset state */
void scpi_port_putc(char c);        /* send one byte to the host */

#endif /* SCPI_H */
