/*
 * SCPI core: line input, header parsing, command lookup, parameter parsing
 * and response framing. See scpi.h.
 */
#include <string.h>
#include "scpi.h"

#define MAX_NODES     6u    /* header nodes, e.g. STAT:QUES:ENAB = 3 */
#define MAX_MNEMONIC  12u

#define IS_DIGIT(c)   ((uint8_t)((c) - '0') < 10u)
#define IS_UPPER(c)   ((uint8_t)((c) - 'A') < 26u)
#define IS_LOWER(c)   ((uint8_t)((c) - 'a') < 26u)
#define IS_ALPHA(c)   (IS_UPPER(c) || IS_LOWER(c))
#define IS_ALNUM(c)   (IS_ALPHA(c) || IS_DIGIT(c) || (c) == '_')
#define IS_SPACE(c)   ((c) == ' ' || (c) == '\t')

typedef struct {
    const char *text;               /* not NUL-terminated */
    uint8_t len;
} node_t;

typedef struct {
    const char *text;
    uint8_t len;
    uint8_t optional;
} pnode_t;

typedef struct {
    uint8_t common;
    uint8_t query;
    const char *start;              /* whole header, for common commands */
    uint8_t len;
    uint8_t count;
    node_t nodes[MAX_NODES];        /* absolute path of a program header */
} header_t;

static char line_buf[SCPI_LINE_SIZE];
static uint8_t line_len;
static uint8_t discard;             /* after an overrun: ignore until LF */
static uint8_t activity;
static uint32_t last_byte_ms;

/* Current SCPI path within the message being executed. */
static node_t path[MAX_NODES];
static uint8_t path_len;

static uint8_t msg_has_output;
static uint8_t unit_has_output;

static char to_upper(char c)
{
    return IS_LOWER(c) ? (char)(c - ('a' - 'A')) : c;
}

static char *skip_space(char *s)
{
    while (IS_SPACE(*s)) {
        s++;
    }
    return s;
}

static uint8_t same_ci(const char *a, const char *b, uint8_t n)
{
    while (n--) {
        if (to_upper(*a++) != to_upper(*b++)) {
            return 0;
        }
    }
    return 1;
}

/* Long form (whole pattern) or short form (its leading non-lower-case part). */
static uint8_t match_node(const char *in, uint8_t in_len, const char *pat, uint8_t pat_len)
{
    uint8_t short_len = 0;

    if (in_len == pat_len && same_ci(in, pat, in_len)) {
        return 1;
    }
    while (short_len < pat_len && !IS_LOWER(pat[short_len])) {
        short_len++;
    }
    return in_len == short_len && same_ci(in, pat, short_len);
}

uint8_t scpi_match_mnemonic(const char *text, const char *pattern)
{
    return match_node(text, (uint8_t)strlen(text), pattern, (uint8_t)strlen(pattern));
}

/* ------------------------------------------------------------------------ */
/* Response framing                                                         */
/* ------------------------------------------------------------------------ */

/* The separator is sent lazily, so a query that fails leaves no stray ';'. */
void scpi_out_char(char c)
{
    if (!unit_has_output) {
        if (msg_has_output) {
            scpi_port_putc(';');
        }
        unit_has_output = 1;
        msg_has_output = 1;
    }
    scpi_port_putc(c);
}

void scpi_out_str(const char *s)
{
    while (*s) {
        scpi_out_char(*s++);
    }
}

void scpi_out_fixed(int32_t v, uint8_t decimals)
{
    char buf[12];
    uint8_t n = 0;
    uint32_t m = (v < 0) ? 0u - (uint32_t)v : (uint32_t)v;

    if (v < 0) {
        scpi_out_char('-');
    }
    do {
        buf[n++] = (char)('0' + (uint8_t)(m % 10u));
        m /= 10u;
    } while (m || n <= decimals);
    while (n) {
        if (n == decimals) {
            scpi_out_char('.');
        }
        scpi_out_char(buf[--n]);
    }
}

void scpi_out_int(int32_t v)
{
    scpi_out_fixed(v, 0);
}

/* ------------------------------------------------------------------------ */
/* Numeric program data                                                     */
/* ------------------------------------------------------------------------ */

#define NUM_OK          0u
#define NUM_NOT_NUMERIC 1u
#define NUM_INVALID     2u
#define NUM_RANGE       3u

#define ACC_LIMIT       214748364UL     /* (2^31 - 1) / 10 */

/* acc = acc * 10 + d, flags overflow beyond 2^31 - 1 */
static uint8_t acc_push(uint32_t *acc, uint8_t d)
{
    if (*acc > ACC_LIMIT || (*acc == ACC_LIMIT && d > 7u)) {
        return 0;
    }
    *acc = *acc * 10u + d;
    return 1;
}

static uint8_t parse_nondecimal(const char *p, uint8_t decimals, uint32_t *acc)
{
    char kind = to_upper(p[1]);
    uint8_t base = (kind == 'H') ? 16u : (kind == 'Q') ? 8u : (kind == 'B') ? 2u : 0u;

    p += 2;
    if (!base || !*p) {
        return NUM_INVALID;
    }
    for (; *p; p++) {
        char c = to_upper(*p);
        uint8_t d = IS_DIGIT(c) ? (uint8_t)(c - '0')
                  : (c >= 'A' && c <= 'F') ? (uint8_t)(c - 'A' + 10) : 99u;
        if (d >= base) {
            return NUM_INVALID;
        }
        if (*acc > (0x7FFFFFFFUL - d) / base) {
            return NUM_RANGE;
        }
        *acc = *acc * base + d;
    }
    while (decimals--) {
        if (!acc_push(acc, 0)) {
            return NUM_RANGE;
        }
    }
    return NUM_OK;
}

/*
 * Parse NRf or #H/#Q/#B into an integer scaled by 10^decimals, rounded half
 * away from zero. Integer arithmetic only.
 */
static uint8_t parse_number(const char *s, uint8_t decimals, int32_t *out)
{
    const char *p = s;
    const char *mant;
    uint32_t acc = 0;
    uint8_t neg = 0;
    uint8_t digits = 0;
    uint8_t big = 0;
    uint8_t round_up = 0;
    int16_t int_digits = 0;
    int16_t exp = 0;
    int16_t power;

    if (*p == '#') {
        uint8_t st = parse_nondecimal(p, decimals, &acc);
        *out = (int32_t)acc;
        return st;
    }
    if (*p == '+' || *p == '-') {
        neg = (*p == '-');
        p++;
    }
    if (!IS_DIGIT(*p) && *p != '.') {
        return (p == s) ? NUM_NOT_NUMERIC : NUM_INVALID;
    }

    /* Validate the syntax and find the exponent. */
    mant = p;
    while (IS_DIGIT(*p)) {
        p++;
        int_digits++;
        digits = 1;
    }
    if (*p == '.') {
        p++;
        while (IS_DIGIT(*p)) {
            p++;
            digits = 1;
        }
    }
    if (!digits) {
        return NUM_INVALID;
    }
    if (*p == 'E' || *p == 'e') {
        uint8_t eneg = 0;
        p++;
        if (*p == '+' || *p == '-') {
            eneg = (*p == '-');
            p++;
        }
        if (!IS_DIGIT(*p)) {
            return NUM_INVALID;
        }
        while (IS_DIGIT(*p)) {
            if (exp < 1000) {
                exp = (int16_t)(exp * 10 + (*p - '0'));
            }
            p++;
        }
        if (eneg) {
            exp = (int16_t)-exp;
        }
    }
    if (*p != '\0') {
        return NUM_INVALID;
    }

    /* Each digit has a power of ten in the result; keep those >= 0 and
     * round on the first one below. */
    power = (int16_t)(int_digits - 1 + exp + decimals);
    for (p = mant; *p && *p != 'E' && *p != 'e'; p++) {
        if (*p == '.') {
            continue;
        }
        if (power >= 0) {
            if (!big && !acc_push(&acc, (uint8_t)(*p - '0'))) {
                big = 1;
            }
        } else if (power == -1) {
            round_up = (*p >= '5');
        }
        power--;
    }
    for (; power >= 0 && acc && !big; power--) {
        if (!acc_push(&acc, 0)) {
            big = 1;
        }
    }
    if (round_up && !big) {
        if (acc >= 0x7FFFFFFFUL) {
            big = 1;
        } else {
            acc++;
        }
    }
    if (big) {
        return NUM_RANGE;
    }
    *out = neg ? -(int32_t)acc : (int32_t)acc;
    return NUM_OK;
}

uint8_t scpi_param_number(const scpi_param_t *p, uint8_t decimals,
                          int32_t min, int32_t max, int32_t *out)
{
    int32_t v = 0;
    uint8_t st;

    if (p->is_string) {
        scpi_push_error(SCPI_ERR_DATA_TYPE, "Data type error");
        return 0;
    }
    if (scpi_match_mnemonic(p->text, "MINimum")) {
        *out = min;
        return 1;
    }
    if (scpi_match_mnemonic(p->text, "MAXimum")) {
        *out = max;
        return 1;
    }
    st = parse_number(p->text, decimals, &v);
    if (st == NUM_NOT_NUMERIC) {
        scpi_push_error(SCPI_ERR_DATA_TYPE, "Data type error");
        return 0;
    }
    if (st == NUM_INVALID) {
        scpi_push_error(SCPI_ERR_NUMERIC_DATA, "Numeric data error");
        return 0;
    }
    if (st == NUM_RANGE || v < min || v > max) {
        scpi_push_error(SCPI_ERR_DATA_OUT_OF_RANGE, "Data out of range");
        return 0;
    }
    *out = v;
    return 1;
}

uint8_t scpi_param_choice(const scpi_param_t *p, const char *const *choices,
                          uint8_t count, uint8_t *out)
{
    uint8_t i;

    if (p->is_string) {
        scpi_push_error(SCPI_ERR_DATA_TYPE, "Data type error");
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (scpi_match_mnemonic(p->text, choices[i])) {
            *out = i;
            return 1;
        }
    }
    scpi_push_error(SCPI_ERR_ILLEGAL_PARAM, "Illegal parameter value");
    return 0;
}

static const char *const bool_choices[] = { "OFF", "ON" };

uint8_t scpi_param_bool(const scpi_param_t *p, uint8_t *out)
{
    int32_t v;

    if (!p->is_string && IS_ALPHA(p->text[0])) {
        return scpi_param_choice(p, bool_choices, 2, out);
    }
    if (!scpi_param_number(p, 0, -0x7FFFFFFFL, 0x7FFFFFFFL, &v)) {
        return 0;
    }
    *out = (v != 0);
    return 1;
}

/* ------------------------------------------------------------------------ */
/* Header parsing and command lookup                                        */
/* ------------------------------------------------------------------------ */

static uint8_t is_header_char(char c)
{
    return IS_ALNUM(c) || c == ':' || c == '?' || c == '*';
}

/* Parse and upper-case the header, leaving *cursor on the separator. */
static uint8_t parse_header(char **cursor, header_t *h)
{
    char *s = *cursor;
    char *e = s;
    const char *stop;
    const char *p;
    uint8_t i;

    while (is_header_char(*e)) {
        *e = to_upper(*e);
        e++;
    }
    if (*e && !IS_SPACE(*e)) {
        if (*e == ',' || *e == '"' || *e == '\'') {
            scpi_push_error(SCPI_ERR_HEADER_SEPARATOR, "Header separator error");
        } else {
            scpi_push_error(SCPI_ERR_INVALID_CHAR, "Invalid character");
        }
        return 0;
    }
    *cursor = e;
    h->start = s;
    h->len = (uint8_t)(e - s);
    h->query = (e > s && e[-1] == '?');
    stop = h->query ? e - 1 : e;

    if (*s == '*') {
        /* <common header> := '*' <letters> ['?'] */
        uint8_t valid = (stop - s) > 1;
        for (p = s + 1; p < stop; p++) {
            if (!IS_ALPHA(*p)) {
                valid = 0;
            }
        }
        if (!valid) {
            scpi_push_error(SCPI_ERR_SYNTAX, "Syntax error");
            return 0;
        }
        h->common = 1;
        return 1;
    }

    h->common = 0;
    p = s;
    if (*p == ':') {
        p++;
        h->count = 0;
    } else {
        h->count = path_len;
        for (i = 0; i < path_len; i++) {
            h->nodes[i] = path[i];
        }
    }
    for (;;) {
        const char *ns = p;
        uint8_t valid;
        uint8_t len;

        while (p < stop && *p != ':') {
            p++;
        }
        len = (uint8_t)(p - ns);
        valid = len > 0 && IS_ALPHA(*ns);
        for (i = 0; i < len; i++) {
            if (!IS_ALNUM(ns[i])) {
                valid = 0;
            }
        }
        if (!valid) {
            scpi_push_error(SCPI_ERR_SYNTAX, "Syntax error");
            return 0;
        }
        if (len > MAX_MNEMONIC) {
            scpi_push_error(SCPI_ERR_MNEMONIC_TOO_LONG, "Program mnemonic too long");
            return 0;
        }
        if (h->count >= MAX_NODES) {
            scpi_push_error(SCPI_ERR_UNDEFINED_HEADER, "Undefined header");
            return 0;
        }
        h->nodes[h->count].text = ns;
        h->nodes[h->count].len = len;
        h->count++;
        if (p == stop) {
            return 1;
        }
        p++;                        /* skip ':' */
    }
}

/* Split "SYSTem:ERRor[:NEXT]?" into nodes; a leading optional node is
 * written "[SOURce:]". */
static uint8_t split_pattern(const char *p, pnode_t *nodes, uint8_t *is_query)
{
    uint8_t n = 0;

    *is_query = 0;
    while (*p && n < MAX_NODES) {
        const char *start;
        uint8_t optional = (*p == '[');

        if (optional) {
            p++;
        }
        if (*p == ':') {
            p++;
        }
        start = p;
        while (IS_ALNUM(*p)) {
            p++;
        }
        nodes[n].text = start;
        nodes[n].len = (uint8_t)(p - start);
        nodes[n].optional = optional;
        n++;
        if (*p == ':' && p[1] == ']') {
            p++;
        }
        if (*p == ']') {
            p++;
        }
        if (*p == '?') {
            *is_query = 1;
            p++;
        }
    }
    return n;
}

static uint8_t nodes_match(const node_t *in, uint8_t n_in, const pnode_t *pat, uint8_t n_pat)
{
    if (n_pat == 0) {
        return n_in == 0;
    }
    if (n_in > 0 && match_node(in->text, in->len, pat->text, pat->len) &&
        nodes_match(in + 1, (uint8_t)(n_in - 1), pat + 1, (uint8_t)(n_pat - 1))) {
        return 1;
    }
    return pat->optional && nodes_match(in, n_in, pat + 1, (uint8_t)(n_pat - 1));
}

static const scpi_command_t *find_command(const scpi_command_t *t, uint8_t n, const header_t *h)
{
    pnode_t pn[MAX_NODES];
    uint8_t np;
    uint8_t query;

    for (; n; n--, t++) {
        const char *pat = t->pattern;

        if (h->common) {
            if (*pat == '*' && strlen(pat) == h->len && same_ci(pat, h->start, h->len)) {
                return t;
            }
            continue;
        }
        if (*pat == '*') {
            continue;
        }
        np = split_pattern(pat, pn, &query);
        if (query == h->query && nodes_match(h->nodes, h->count, pn, np)) {
            return t;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------------ */
/* Parameter section                                                        */
/* ------------------------------------------------------------------------ */

/* Split the parameters into comma-separated program data, in place. */
static uint8_t parse_params(char *c, scpi_params_t *pl)
{
    pl->count = 0;
    c = skip_space(c);
    if (!*c) {
        return 1;
    }
    for (;;) {
        scpi_param_t *p;
        char *e;
        uint8_t more;

        if (pl->count >= SCPI_MAX_PARAMS) {
            scpi_push_error(SCPI_ERR_PARAM_NOT_ALLOWED, "Parameter not allowed");
            return 0;
        }
        p = &pl->p[pl->count++];
        c = skip_space(c);

        if (*c == '"' || *c == '\'') {
            /* String data; a doubled quote stands for one quote. */
            char quote = *c++;
            char *w = c;

            p->text = c;
            p->is_string = 1;
            for (;;) {
                if (!*c) {
                    scpi_push_error(SCPI_ERR_INVALID_STRING, "Invalid string data");
                    return 0;
                }
                if (*c == quote) {
                    if (c[1] == quote) {
                        *w++ = quote;
                        c += 2;
                        continue;
                    }
                    c++;
                    break;
                }
                *w++ = *c++;
            }
            *w = '\0';
            c = skip_space(c);
            if (*c == ',') {
                c++;
                continue;
            }
            if (!*c) {
                return 1;
            }
            scpi_push_error(SCPI_ERR_INVALID_SEPARATOR, "Invalid separator");
            return 0;
        }

        p->text = c;
        p->is_string = 0;
        while (*c && *c != ',') {
            c++;
        }
        more = (*c == ',');
        e = c;
        while (e > p->text && IS_SPACE(e[-1])) {
            e--;
        }
        if (e == p->text) {
            scpi_push_error(SCPI_ERR_SYNTAX, "Syntax error");
            return 0;
        }
        *e = '\0';
        if (strchr(p->text, ' ') || strchr(p->text, '\t')) {
            scpi_push_error(SCPI_ERR_INVALID_SEPARATOR, "Invalid separator");
            return 0;
        }
        if (!more) {
            return 1;
        }
        c++;
    }
}

/* ------------------------------------------------------------------------ */
/* Message execution                                                        */
/* ------------------------------------------------------------------------ */

/* Returns 0 on a command error, which ends the program message. */
static uint8_t execute_unit(char *unit)
{
    header_t h;
    scpi_params_t pl;
    const scpi_command_t *cmd;
    char *cursor = unit;
    uint8_t i;

    if (!parse_header(&cursor, &h) || !parse_params(cursor, &pl)) {
        return 0;
    }
    cmd = find_command(scpi_common_commands, scpi_common_command_count, &h);
    if (!cmd) {
        cmd = find_command(scpi_device_commands, scpi_device_command_count, &h);
    }
    if (!cmd) {
        scpi_push_error(SCPI_ERR_UNDEFINED_HEADER, "Undefined header");
        return 0;
    }
    if (pl.count < cmd->min_params) {
        scpi_push_error(SCPI_ERR_MISSING_PARAM, "Missing parameter");
        return 0;
    }
    if (pl.count > cmd->max_params) {
        scpi_push_error(SCPI_ERR_PARAM_NOT_ALLOWED, "Parameter not allowed");
        return 0;
    }
    /* The path for the next unit is this header without its leaf node. */
    if (!h.common) {
        path_len = (uint8_t)(h.count - 1);
        for (i = 0; i < path_len; i++) {
            path[i] = h.nodes[i];
        }
    }
    cmd->handler(&pl, cmd->arg);
    return 1;
}

void scpi_execute(char *line)
{
    char *cursor = line;

    path_len = 0;
    msg_has_output = 0;
    while (cursor) {
        /* The unit ends at the first ';' outside string data. */
        char *unit = cursor;
        char *p;
        char *e;
        char quote = 0;

        for (p = unit; *p; p++) {
            if (quote) {
                if (*p == quote) {
                    quote = 0;
                }
            } else if (*p == '"' || *p == '\'') {
                quote = *p;
            } else if (*p == ';') {
                break;
            }
        }
        if (*p == ';') {
            *p = '\0';
            cursor = p + 1;
        } else {
            cursor = 0;
        }
        unit = skip_space(unit);
        e = unit + strlen(unit);
        while (e > unit && IS_SPACE(e[-1])) {
            e--;
        }
        *e = '\0';
        if (!*unit) {
            continue;               /* blank line or empty unit */
        }
        unit_has_output = 0;
        if (!execute_unit(unit)) {
            break;
        }
    }
    if (msg_has_output) {
        scpi_port_putc('\n');
    }
}

/* ------------------------------------------------------------------------ */
/* Line input                                                               */
/* ------------------------------------------------------------------------ */

void scpi_init(void)
{
    line_len = 0;
    discard = 0;
    activity = 0;
    path_len = 0;
    scpi_status_power_on();
}

void scpi_feed(char c)
{
    activity = 1;
    if (discard) {
        if (c == '\n') {
            discard = 0;
            line_len = 0;
        }
        return;
    }
    if (c == '\r') {
        return;
    }
    if (c == '\n') {
        line_buf[line_len] = '\0';
        line_len = 0;
        scpi_execute(line_buf);
        return;
    }
    if (line_len < SCPI_LINE_SIZE - 1u) {
        line_buf[line_len++] = c;
    } else {
        scpi_push_error(SCPI_ERR_INPUT_OVERRUN, "Input buffer overrun");
        discard = 1;
        line_len = 0;
    }
}

void scpi_poll(uint32_t now_ms)
{
    if (activity) {
        activity = 0;
        last_byte_ms = now_ms;
        return;
    }
    if ((uint32_t)(now_ms - last_byte_ms) > SCPI_IDLE_FLUSH_MS) {
        /* A fragment without Line Feed was cut short; drop it so the next
         * command is parsed from a clean buffer. */
        if (line_len) {
            line_len = 0;
            scpi_push_error(SCPI_ERR_QUERY_UNTERMINATED,
                            "Query UNTERMINATED;Incomplete command discarded");
        }
        discard = 0;
    }
}
