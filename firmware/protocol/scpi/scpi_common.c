/*
 * IEEE 488.2 common commands, SYSTem and STATus subsystems. See scpi.h.
 */
#include "scpi.h"

/* STATus handlers: arg = register (bit 0: 0 = OPERation, 1 = QUEStionable)
 * and field index into scpi_reg_t (bits 1..3). */
#define REG_OPER      0u
#define REG_QUES      1u
#define F_COND        (0u << 1)
#define F_EVENT       (1u << 1)
#define F_ENABLE      (2u << 1)
#define F_PTR         (3u << 1)
#define F_NTR         (4u << 1)

static uint16_t *status_field(uint8_t arg)
{
    scpi_reg_t *reg = (arg & 1u) ? &scpi_ques : &scpi_oper;
    return &((uint16_t *)reg)[arg >> 1];
}

static uint8_t parse_byte(const scpi_param_t *p, uint8_t *out)
{
    int32_t v;

    if (!scpi_param_number(p, 0, 0, 255, &v)) {
        return 0;
    }
    *out = (uint8_t)v;
    return 1;
}

/* ---- IEEE 488.2 --------------------------------------------------------- */

static void cmd_idn(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_str(scpi_idn);
}

static void cmd_cls(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_clear_status();
}

static void cmd_rst(const scpi_params_t *p, uint8_t arg)
{
    /* Device settings only; status, enables and error queue stay. */
    (void)p;
    (void)arg;
    scpi_device_reset();
}

static void cmd_opc(const scpi_params_t *p, uint8_t arg)
{
    /* Every operation is synchronous, so it is already complete. */
    (void)p;
    (void)arg;
    scpi_raise_event(SCPI_ESR_OPC);
}

static void cmd_nop(const scpi_params_t *p, uint8_t arg)
{
    /* *WAI: nothing can be pending. */
    (void)p;
    (void)arg;
}

static void cmd_one(const scpi_params_t *p, uint8_t arg)
{
    /* *OPC?: always complete. */
    (void)p;
    (void)arg;
    scpi_out_int(1);
}

static void cmd_esr_q(const scpi_params_t *p, uint8_t arg)
{
    /* Reading the ESR clears it. */
    (void)p;
    (void)arg;
    scpi_out_int(scpi_esr);
    scpi_esr = 0;
}

static void cmd_ese(const scpi_params_t *p, uint8_t arg)
{
    (void)arg;
    parse_byte(&p->p[0], &scpi_ese);
}

static void cmd_ese_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(scpi_ese);
}

static void cmd_sre(const scpi_params_t *p, uint8_t arg)
{
    uint8_t v;

    (void)arg;
    if (parse_byte(&p->p[0], &v)) {
        scpi_sre = v & (uint8_t)~SCPI_STB_MSS;  /* MSS cannot enable itself */
    }
}

static void cmd_sre_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(scpi_sre);
}

static void cmd_stb_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(scpi_status_byte());
}

/* ---- SYSTem ------------------------------------------------------------- */

static void out_error(void)
{
    const char *text;
    int16_t code = scpi_pop_error(&text);

    scpi_out_int(code);
    scpi_out_char(',');
    scpi_out_char('"');
    scpi_out_str(text);
    scpi_out_char('"');
}

static void cmd_err_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    out_error();
}

static void cmd_err_all_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    out_error();
    while (scpi_error_count()) {
        scpi_out_char(',');
        out_error();
    }
}

static void cmd_err_count_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(scpi_error_count());
}

static void cmd_vers_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_str("1999.0");
}

/* ---- STATus ------------------------------------------------------------- */

static void cmd_stat_q(const scpi_params_t *p, uint8_t arg)
{
    uint16_t *f = status_field(arg);

    (void)p;
    scpi_out_int(*f);
    if ((arg & ~1u) == F_EVENT) {
        *f = 0;                     /* reading an event register clears it */
    }
}

/* Accepts MINimum, MAXimum and DEFault; bit 15 always reads 0. */
static void cmd_stat_set(const scpi_params_t *p, uint8_t arg)
{
    int32_t v;

    if (!p->p[0].is_string && scpi_match_mnemonic(p->p[0].text, "DEFault")) {
        v =((arg & ~1u) == F_PTR) ? SCPI_STATUS_MASK : 0;
    } else if (!scpi_param_number(&p->p[0], 0, 0, 0xFFFF, &v)) {
        return;
    }
    *status_field(arg) = (uint16_t)v & SCPI_STATUS_MASK;
}

static void cmd_stat_preset(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_preset_status();
}

/* ---- Table -------------------------------------------------------------- */

const scpi_command_t scpi_common_commands[] = {
    { "*IDN?",                            cmd_idn,         0, 0, 0 },
    { "*CLS",                             cmd_cls,         0, 0, 0 },
    { "*RST",                             cmd_rst,         0, 0, 0 },
    { "*OPC",                             cmd_opc,         0, 0, 0 },
    { "*OPC?",                            cmd_one,         0, 0, 0 },
    { "*WAI",                             cmd_nop,         0, 0, 0 },
    { "*ESR?",                            cmd_esr_q,       0, 0, 0 },
    { "*ESE",                             cmd_ese,         1, 1, 0 },
    { "*ESE?",                            cmd_ese_q,       0, 0, 0 },
    { "*SRE",                             cmd_sre,         1, 1, 0 },
    { "*SRE?",                            cmd_sre_q,       0, 0, 0 },
    { "*STB?",                            cmd_stb_q,       0, 0, 0 },

    { "SYSTem:ERRor[:NEXT]?",             cmd_err_q,       0, 0, 0 },
    { "SYSTem:ERRor:ALL?",                cmd_err_all_q,   0, 0, 0 },
    { "SYSTem:ERRor:COUNt?",              cmd_err_count_q, 0, 0, 0 },
    { "SYSTem:VERSion?",                  cmd_vers_q,      0, 0, 0 },

    { "STATus:OPERation[:EVENt]?",        cmd_stat_q,      0, 0, REG_OPER | F_EVENT },
    { "STATus:OPERation:CONDition?",      cmd_stat_q,      0, 0, REG_OPER | F_COND },
    { "STATus:OPERation:ENABle",          cmd_stat_set,    1, 1, REG_OPER | F_ENABLE },
    { "STATus:OPERation:ENABle?",         cmd_stat_q,      0, 0, REG_OPER | F_ENABLE },
    { "STATus:OPERation:PTRansition",     cmd_stat_set,    1, 1, REG_OPER | F_PTR },
    { "STATus:OPERation:PTRansition?",    cmd_stat_q,      0, 0, REG_OPER | F_PTR },
    { "STATus:OPERation:NTRansition",     cmd_stat_set,    1, 1, REG_OPER | F_NTR },
    { "STATus:OPERation:NTRansition?",    cmd_stat_q,      0, 0, REG_OPER | F_NTR },
    { "STATus:QUEStionable[:EVENt]?",     cmd_stat_q,      0, 0, REG_QUES | F_EVENT },
    { "STATus:QUEStionable:CONDition?",   cmd_stat_q,      0, 0, REG_QUES | F_COND },
    { "STATus:QUEStionable:ENABle",       cmd_stat_set,    1, 1, REG_QUES | F_ENABLE },
    { "STATus:QUEStionable:ENABle?",      cmd_stat_q,      0, 0, REG_QUES | F_ENABLE },
    { "STATus:QUEStionable:PTRansition",  cmd_stat_set,    1, 1, REG_QUES | F_PTR },
    { "STATus:QUEStionable:PTRansition?", cmd_stat_q,      0, 0, REG_QUES | F_PTR },
    { "STATus:QUEStionable:NTRansition",  cmd_stat_set,    1, 1, REG_QUES | F_NTR },
    { "STATus:QUEStionable:NTRansition?", cmd_stat_q,      0, 0, REG_QUES | F_NTR },
    { "STATus:PRESet",                    cmd_stat_preset, 0, 0, 0 },
};

const uint8_t scpi_common_command_count =
    (uint8_t)(sizeof(scpi_common_commands) / sizeof(scpi_common_commands[0]));
