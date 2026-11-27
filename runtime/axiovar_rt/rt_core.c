#define _POSIX_C_SOURCE 200809L
#include "axiovar_rt.h"

#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

/* =========================================================================
 * Memoria y Pánico
 * ========================================================================= */
void axv_panic(const char* message) {
    fprintf(stderr, "axiovar panic: %s\n", message ? message : "error fatal");
    exit(101);
}

void axv_rt_panic(axv_str message) {
    fprintf(stderr, "axiovar panic: %.*s\n", (int)message.byte_len, message.data ? message.data : "");
    exit(101);
}

void* axv_alloc(size_t elem_size, size_t count) {
    if (elem_size == 0 || count == 0) return calloc(1, 1);
    if (count > SIZE_MAX / elem_size) return NULL;
    return calloc(count, elem_size);
}

void axv_free(void* ptr) {
    free(ptr);
}

size_t axv_bounds_check(int64_t index, size_t length) {
    if (index < 0 || (size_t)index >= length) {
        fprintf(stderr,
                "axiovar panic: índice fuera de rango (índice = %" PRId64 ", longitud = %zu)\n",
                index, length);
        exit(101);
    }
    return (size_t)index;
}

/* =========================================================================
 * Strings UTF-8
 * ========================================================================= */
axv_str axv_str_from_cstr(const char* s) {
    if (!s) return axv_str_empty();
    return (axv_str){s, strlen(s), false};
}

axv_str axv_str_empty(void) {
    return (axv_str){"", 0, false};
}

void axv_str_free(axv_str s) {
    if (s.owned && s.data) {
        free((void*)s.data);
    }
}

size_t axv_str_byte_len(axv_str s) {
    return s.byte_len;
}

size_t axv_str_char_len(axv_str s) {
    size_t count = 0;
    for (size_t i = 0; i < s.byte_len; ++i) {
        unsigned char c = (unsigned char)s.data[i];
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

uint32_t axv_str_char_at(axv_str s, size_t char_index) {
    size_t idx = 0;
    size_t i = 0;
    while (i < s.byte_len) {
        unsigned char c = (unsigned char)s.data[i];
        uint32_t cp = 0;
        size_t step = 1;
        if ((c & 0x80) == 0) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < s.byte_len) {
            cp = ((c & 0x1F) << 6) | ((unsigned char)s.data[i + 1] & 0x3F);
            step = 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.byte_len) {
            cp = ((c & 0x0F) << 12) | (((unsigned char)s.data[i + 1] & 0x3F) << 6) |
                 ((unsigned char)s.data[i + 2] & 0x3F);
            step = 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < s.byte_len) {
            cp = ((c & 0x07) << 18) | (((unsigned char)s.data[i + 1] & 0x3F) << 12) |
                 (((unsigned char)s.data[i + 2] & 0x3F) << 6) |
                 ((unsigned char)s.data[i + 3] & 0x3F);
            step = 4;
        } else {
            cp = 0xFFFD;
        }
        if (idx == char_index) return cp;
        ++idx;
        i += step;
    }
    axv_panic("índice de carácter UTF-8 fuera de rango");
    return 0;
}

axv_str axv_str_concat(axv_str a, axv_str b) {
    size_t total = a.byte_len + b.byte_len;
    char* buf = (char*)malloc(total + 1);
    if (!buf) axv_panic("sin memoria en axv_str_concat");
    if (a.byte_len > 0) memcpy(buf, a.data, a.byte_len);
    if (b.byte_len > 0) memcpy(buf + a.byte_len, b.data, b.byte_len);
    buf[total] = '\0';
    return (axv_str){buf, total, true};
}

bool axv_str_eq(axv_str a, axv_str b) {
    if (a.byte_len != b.byte_len) return false;
    if (a.byte_len == 0) return true;
    return memcmp(a.data, b.data, a.byte_len) == 0;
}

int32_t axv_str_cmp(axv_str a, axv_str b) {
    size_t m = a.byte_len < b.byte_len ? a.byte_len : b.byte_len;
    int r = (m > 0) ? memcmp(a.data, b.data, m) : 0;
    if (r != 0) return (r < 0) ? -1 : 1;
    if (a.byte_len < b.byte_len) return -1;
    if (a.byte_len > b.byte_len) return 1;
    return 0;
}

int64_t axv_str_find(axv_str haystack, axv_str needle) {
    if (needle.byte_len == 0) return 0;
    if (needle.byte_len > haystack.byte_len) return -1;
    for (size_t i = 0; i <= haystack.byte_len - needle.byte_len; ++i) {
        if (memcmp(haystack.data + i, needle.data, needle.byte_len) == 0) {
            return (int64_t)i;
        }
    }
    return -1;
}

axv_str axv_str_replace(axv_str s, axv_str from, axv_str to) {
    if (from.byte_len == 0) return axv_str_concat(s, axv_str_empty());
    size_t count = 0;
    for (size_t i = 0; i + from.byte_len <= s.byte_len;) {
        if (memcmp(s.data + i, from.data, from.byte_len) == 0) {
            ++count;
            i += from.byte_len;
        } else {
            ++i;
        }
    }
    size_t new_len = s.byte_len - count * from.byte_len + count * to.byte_len;
    char* out = (char*)malloc(new_len + 1);
    if (!out) axv_panic("sin memoria en axv_str_replace");
    size_t w = 0;
    for (size_t i = 0; i < s.byte_len;) {
        if (i + from.byte_len <= s.byte_len && memcmp(s.data + i, from.data, from.byte_len) == 0) {
            if (to.byte_len > 0) memcpy(out + w, to.data, to.byte_len);
            w += to.byte_len;
            i += from.byte_len;
        } else {
            out[w++] = s.data[i++];
        }
    }
    out[w] = '\0';
    return (axv_str){out, new_len, true};
}

axv_str axv_str_substr(axv_str s, size_t start, size_t len) {
    if (start > s.byte_len) return axv_str_empty();
    if (start + len > s.byte_len) len = s.byte_len - start;
    char* out = (char*)malloc(len + 1);
    if (!out) axv_panic("sin memoria en axv_str_substr");
    if (len > 0) memcpy(out, s.data + start, len);
    out[len] = '\0';
    return (axv_str){out, len, true};
}

axv_str axv_fmt_i64(int64_t v) {
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%" PRId64, v);
    char* out = (char*)malloc((size_t)n + 1);
    memcpy(out, buf, (size_t)n + 1);
    return (axv_str){out, (size_t)n, true};
}

axv_str axv_fmt_u64(uint64_t v) {
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%" PRIu64, v);
    char* out = (char*)malloc((size_t)n + 1);
    memcpy(out, buf, (size_t)n + 1);
    return (axv_str){out, (size_t)n, true};
}

axv_str axv_fmt_f64(double v) {
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%g", v);
    char* out = (char*)malloc((size_t)n + 1);
    memcpy(out, buf, (size_t)n + 1);
    return (axv_str){out, (size_t)n, true};
}

axv_str axv_fmt_bool(bool v) {
    return axv_str_from_cstr(v ? "true" : "false");
}

axv_str axv_fmt_char(uint32_t cp) {
    char* out = (char*)malloc(5);
    size_t n = 0;
    if (cp <= 0x7F) {
        out[n++] = (char)cp;
    } else if (cp <= 0x7FF) {
        out[n++] = (char)(0xC0 | (cp >> 6));
        out[n++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp <= 0xFFFF) {
        out[n++] = (char)(0xE0 | (cp >> 12));
        out[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[n++] = (char)(0x80 | (cp & 0x3F));
    } else {
        out[n++] = (char)(0xF0 | (cp >> 18));
        out[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[n++] = (char)(0x80 | (cp & 0x3F));
    }
    out[n] = '\0';
    return (axv_str){out, n, true};
}

axv_str axv_fmt_bigint(axv_bigint v, uint16_t width, bool is_signed) {
    bool neg = false;
    axv_bigint cur = axv_big_mask(v, width, is_signed);
    if (is_signed && ((cur.limbs[(width - 1) / 64] >> ((width - 1) % 64)) & 1ULL)) {
        neg = true;
        cur = axv_big_neg(cur, width, false);
    }
    char rev[350];
    size_t len = 0;
    axv_bigint zero = axv_big_from_u64(0);
    axv_bigint ten = axv_big_from_u64(10);
    if (axv_big_cmp(cur, zero, width, false) == 0) {
        rev[len++] = '0';
    } else {
        while (axv_big_cmp(cur, zero, width, false) != 0) {
            axv_bigint rem = axv_big_rem(cur, ten, width, false);
            rev[len++] = (char)('0' + (rem.limbs[0] % 10));
            cur = axv_big_div(cur, ten, width, false);
        }
    }
    if (neg) rev[len++] = '-';
    char* out = (char*)malloc(len + 1);
    for (size_t i = 0; i < len; ++i) out[i] = rev[len - 1 - i];
    out[len] = '\0';
    return (axv_str){out, len, true};
}

/* =========================================================================
 * Vec<T>
 * ========================================================================= */
axv_vec axv_vec_new(size_t elem_size) {
    return (axv_vec){NULL, 0, 0, elem_size > 0 ? elem_size : 1};
}

void axv_vec_free(axv_vec* v) {
    if (v && v->data) {
        free(v->data);
        v->data = NULL;
        v->len = 0;
        v->cap = 0;
    }
}

void axv_vec_push(axv_vec* v, const void* elem) {
    if (v->len == v->cap) {
        size_t new_cap = (v->cap == 0) ? 8 : v->cap * 2;
        uint8_t* nd = (uint8_t*)realloc(v->data, new_cap * v->elem_size);
        if (!nd) axv_panic("sin memoria en Vec.push");
        v->data = nd;
        v->cap = new_cap;
    }
    memcpy(v->data + v->len * v->elem_size, elem, v->elem_size);
    ++v->len;
}

void axv_vec_pop(axv_vec* v, void* out_elem) {
    if (v->len == 0) axv_panic("Vec.pop sobre vector vacío");
    --v->len;
    if (out_elem) memcpy(out_elem, v->data + v->len * v->elem_size, v->elem_size);
}

void* axv_vec_get_ptr(axv_vec* v, int64_t index) {
    size_t idx = axv_bounds_check(index, v->len);
    return v->data + idx * v->elem_size;
}

size_t axv_vec_len(const axv_vec* v) {
    return v ? v->len : 0;
}

axv_vec axv_str_split(axv_str s, axv_str sep) {
    axv_vec vec = axv_vec_new(sizeof(axv_str));
    if (sep.byte_len == 0) {
        axv_vec_push(&vec, &s);
        return vec;
    }
    size_t start = 0;
    for (size_t i = 0; i + sep.byte_len <= s.byte_len;) {
        if (memcmp(s.data + i, sep.data, sep.byte_len) == 0) {
            axv_str part = axv_str_substr(s, start, i - start);
            axv_vec_push(&vec, &part);
            i += sep.byte_len;
            start = i;
        } else {
            ++i;
        }
    }
    axv_str tail = axv_str_substr(s, start, s.byte_len - start);
    axv_vec_push(&vec, &tail);
    return vec;
}

axv_str axv_str_join(const axv_vec* parts, axv_str sep) {
    if (!parts || parts->len == 0) return axv_str_empty();
    const axv_str* items = (const axv_str*)parts->data;
    size_t total = (parts->len - 1) * sep.byte_len;
    for (size_t i = 0; i < parts->len; ++i) total += items[i].byte_len;
    char* out = (char*)malloc(total + 1);
    size_t w = 0;
    for (size_t i = 0; i < parts->len; ++i) {
        if (i > 0 && sep.byte_len > 0) {
            memcpy(out + w, sep.data, sep.byte_len);
            w += sep.byte_len;
        }
        if (items[i].byte_len > 0) {
            memcpy(out + w, items[i].data, items[i].byte_len);
            w += items[i].byte_len;
        }
    }
    out[w] = '\0';
    return (axv_str){out, total, true};
}

/* =========================================================================
 * Consola
 * ========================================================================= */
void axv_console_out(axv_str s) {
    if (s.byte_len > 0) fwrite(s.data, 1, s.byte_len, stdout);
    fputc('\n', stdout);
    fflush(stdout);
}

void axv_console_raw(axv_str s) {
    if (s.byte_len > 0) fwrite(s.data, 1, s.byte_len, stdout);
    fflush(stdout);
}

void axv_console_err(axv_str s) {
    if (s.byte_len > 0) fwrite(s.data, 1, s.byte_len, stderr);
    fputc('\n', stderr);
    fflush(stderr);
}

axv_str axv_console_input(void) {
    char* line = NULL;
    size_t cap = 0;
    ssize_t n = getline(&line, &cap, stdin);
    if (n <= 0) {
        free(line);
        return axv_str_empty();
    }
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
        line[--n] = '\0';
    }
    return (axv_str){line, (size_t)n, true};
}

uint32_t axv_console_readkey(void) {
    struct termios oldt, newt;
    bool is_tty = isatty(STDIN_FILENO) != 0;
    if (is_tty) {
        tcgetattr(STDIN_FILENO, &oldt);
        newt = oldt;
        newt.c_lflag &= ~(unsigned)(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    }
    int c = getchar();
    if (is_tty) {
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    }
    return (c == EOF) ? 0U : (uint32_t)(unsigned char)c;
}

/* =========================================================================
 * Concurrencia POSIX (pthreads)
 * ========================================================================= */
struct axv_task {
    pthread_t thread;
    void* result;
    axv_task_fn fn;
    void* arg;
};

static void* task_trampoline(void* p) {
    axv_task* t = (axv_task*)p;
    t->result = t->fn(t->arg);
    return NULL;
}

axv_task* axv_task_spawn(axv_task_fn fn, void* arg) {
    axv_task* t = (axv_task*)malloc(sizeof(axv_task));
    if (!t) axv_panic("sin memoria en spawn");
    t->fn = fn;
    t->arg = arg;
    t->result = NULL;
    if (pthread_create(&t->thread, NULL, task_trampoline, t) != 0) {
        free(t);
        axv_panic("no se pudo crear hilo POSIX");
    }
    return t;
}

void* axv_task_join(axv_task* task) {
    if (!task) return NULL;
    pthread_join(task->thread, NULL);
    void* res = task->result;
    free(task);
    return res;
}

struct axv_mutex {
    pthread_mutex_t mu;
    uint8_t* data;
    size_t size;
};

axv_mutex* axv_mutex_new(size_t value_size, const void* initial_value) {
    axv_mutex* m = (axv_mutex*)malloc(sizeof(axv_mutex));
    if (!m) axv_panic("sin memoria en Mutex.new");
    pthread_mutex_init(&m->mu, NULL);
    m->size = value_size > 0 ? value_size : 1;
    m->data = (uint8_t*)calloc(1, m->size);
    if (initial_value && value_size > 0) memcpy(m->data, initial_value, value_size);
    return m;
}

void axv_mutex_lock(axv_mutex* m) { pthread_mutex_lock(&m->mu); }
void axv_mutex_unlock(axv_mutex* m) { pthread_mutex_unlock(&m->mu); }
void* axv_mutex_data(axv_mutex* m) { return m->data; }

void axv_mutex_free(axv_mutex* m) {
    if (!m) return;
    pthread_mutex_destroy(&m->mu);
    free(m->data);
    free(m);
}

typedef struct axv_chan_node {
    uint8_t* bytes;
    struct axv_chan_node* next;
} axv_chan_node;

struct axv_channel {
    pthread_mutex_t mu;
    pthread_cond_t cv;
    size_t elem_size;
    axv_chan_node* head;
    axv_chan_node* tail;
};

axv_channel* axv_channel_new(size_t elem_size) {
    axv_channel* ch = (axv_channel*)malloc(sizeof(axv_channel));
    if (!ch) axv_panic("sin memoria en Channel.new");
    pthread_mutex_init(&ch->mu, NULL);
    pthread_cond_init(&ch->cv, NULL);
    ch->elem_size = elem_size > 0 ? elem_size : 1;
    ch->head = NULL;
    ch->tail = NULL;
    return ch;
}

void axv_channel_send(axv_channel* ch, const void* elem) {
    axv_chan_node* node = (axv_chan_node*)malloc(sizeof(axv_chan_node));
    node->bytes = (uint8_t*)malloc(ch->elem_size);
    memcpy(node->bytes, elem, ch->elem_size);
    node->next = NULL;

    pthread_mutex_lock(&ch->mu);
    if (ch->tail) ch->tail->next = node;
    else ch->head = node;
    ch->tail = node;
    pthread_cond_signal(&ch->cv);
    pthread_mutex_unlock(&ch->mu);
}

void axv_channel_recv(axv_channel* ch, void* out_elem) {
    pthread_mutex_lock(&ch->mu);
    while (!ch->head) {
        pthread_cond_wait(&ch->cv, &ch->mu);
    }
    axv_chan_node* node = ch->head;
    ch->head = node->next;
    if (!ch->head) ch->tail = NULL;
    pthread_mutex_unlock(&ch->mu);

    if (out_elem) memcpy(out_elem, node->bytes, ch->elem_size);
    free(node->bytes);
    free(node);
}

void axv_channel_free(axv_channel* ch) {
    if (!ch) return;
    axv_chan_node* cur = ch->head;
    while (cur) {
        axv_chan_node* nxt = cur->next;
        free(cur->bytes);
        free(cur);
        cur = nxt;
    }
    pthread_cond_destroy(&ch->cv);
    pthread_mutex_destroy(&ch->mu);
    free(ch);
}
