#include "defuser.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#define MAX_FIELDS 8

/*
 * 把 values 中的 count 个整数写成一行“空格分隔的无符号十进制整数”，存入 out。
 * 成功返回 0；count 为 0（还没有实现）、snprintf 出错或结果被截断时返回非零。
 */
static int write_answer(char *out, size_t cap, const uint32_t *values, size_t count) {
    size_t used = 0;
    for (size_t i = 0; i < count; ++i) {
        int size = snprintf(out + used, cap - used, "%s%" PRIu32, i ? " " : "", values[i]);
        if (size < 0 || (size_t)size >= cap - used) return 1;
        used += (size_t)size;
    }
    return count == 0;
}

int solve_phase_1(uint64_t challenge, char *out, size_t cap) {
    uint32_t values[MAX_FIELDS] = {0};
    uint32_t lo = (uint32_t)challenge;
    uint32_t hi = (uint32_t)(challenge >> 32);
    uint32_t mid = (uint32_t)(challenge >> 16);
    uint32_t step0 = (lo * 5u) ^ (hi + 0x6f0au);
    uint32_t step1 = (mid + 0xee47u) ^ hi;
    uint32_t step2 = (step1 * 5u + lo) ^ 0x2427u;
    values[0] = step2 ^ step0;
    return write_answer(out, cap, values, 1);
}

int solve_phase_2(uint64_t challenge, char *out, size_t cap) {
    uint32_t values[MAX_FIELDS] = {0};
    values[0] = ((uint32_t)(challenge >> 45) * 2u & 0x7eu) + 5u;
    for (unsigned k = 1; k < 6; ++k) {
        uint32_t bits = (uint32_t)(challenge >> (16u + 2u * (k - 1u))) & 0x1fu;
        values[k] = (bits ^ (uint32_t)(k + 2u)) + 3u * values[k - 1u];
    }
    return write_answer(out, cap, values, 6);
}

int solve_phase_3(uint64_t challenge, char *out, size_t cap) {
    uint32_t values[MAX_FIELDS] = {0};
    uint32_t index = (uint32_t)challenge & 7u;
    uint32_t x = (uint32_t)(challenge >> 3) ^ (uint32_t)(challenge >> 32);
    switch (index) {
    case 0: values[1] = (4u * x) ^ 0x98adu; break;
    case 1: values[1] = (x ^ 0xb374u) + (x >> 2); break;
    case 2: values[1] = (x ^ 0x849au) + (x >> 1); break;
    case 3: values[1] = 5u * x + 0x21912u; break;
    case 4: values[1] = (2u * x) ^ 0x378eu; break;
    case 5: values[1] = 5u * x + 0x2288u; break;
    case 6: values[1] = 5u * x + 0x28951u; break;
    default: values[1] = 5u * x + 0x1d49u; break;
    }
    values[0] = index;
    return write_answer(out, cap, values, 2);
}

static uint32_t p4_walk(uint32_t target, uint32_t lo, uint32_t hi, uint32_t key) {
    uint32_t mid = ((hi - lo) >> 1) + lo;
    if (target == mid) {
        return (mid + 0xe0u) ^ key;
    }
    uint32_t ebx = mid + key;
    if (target < mid) {
        uint32_t r = p4_walk(target, lo, mid - 1u, key);
        return (r * 3u) ^ ebx ^ 0x19u;
    }
    uint32_t r = p4_walk(target, mid + 1u, hi, key);
    return (r * 3u) ^ ebx ^ 0x18u;
}

int solve_phase_4(uint64_t challenge, char *out, size_t cap) {
    uint32_t values[MAX_FIELDS] = {0};
    uint32_t target = (uint32_t)challenge & 0x7fu;
    uint32_t key = (uint32_t)(challenge >> 7) ^ (uint32_t)(challenge >> 32);
    values[0] = p4_walk(target, 0u, 0x7fu, key);
    return write_answer(out, cap, values, 1);
}

struct p5_node {
    int next;
    uint32_t value;
    uint32_t weight;
};

static const struct p5_node p5_nodes[] = {
    { 7, 318u,  0x674u},   /* 0x405ba0 */
    { 0, 2424u, 0xbdb3u},  /* 0x405bb0 */
    { -1, 625u, 0x20d8u},  /* 0x405bc0 */
    { 4, 2697u, 0xd53cu},  /* 0x405bd0 */
    { 8, 877u,  0x29aau},  /* 0x405be0 */
    { 1, 1859u, 0x457eu},  /* 0x405bf0 */
    {10, 1617u, 0x918eu},  /* 0x405c00 */
    { 2, 1371u, 0xdbb1u},  /* 0x405c10 */
    { 5, 2871u, 0x11b9u},  /* 0x405c20 */
    {11, 2182u, 0xae5fu},  /* 0x405c30 */
    { 9, 1054u, 0x79a8u},  /* 0x405c40 */
    { 3, 98u,   0xa37eu},  /* 0x405c50 */
};

static const unsigned p5_heads[8] = {6, 10, 9, 11, 3, 4, 8, 5};

int solve_phase_5(uint64_t challenge, char *out, size_t cap) {
    uint32_t values[MAX_FIELDS] = {0};
    unsigned node = p5_heads[(unsigned)challenge & 7u];
    uint32_t x = ((uint32_t)(challenge >> 6) ^ (uint32_t)(challenge >> 32)
                  ^ 0x5373u) + p5_nodes[node].weight;
    x *= 5u;
    x ^= p5_nodes[node].value;
    values[1] = p5_nodes[node].value;
    unsigned extra = (unsigned)((challenge >> 3) & 3u);
    for (unsigned i = 0; i < extra; ++i) {
        node = (unsigned)p5_nodes[node].next;
        x += p5_nodes[node].weight;
        x *= 5u;
        x ^= p5_nodes[node].value;
        values[1] = p5_nodes[node].value;
    }
    values[0] = x;
    return write_answer(out, cap, values, 2);
}

static uint32_t p6_op(unsigned index, uint32_t x) {
    switch (index) {
    case 0: return ((x >> 5) ^ x) + 0xadd2u;
    case 1: return (x ^ 0x99bbu) + (x << 7);
    case 2: return (x + 0x3e1fu) ^ (x >> 1);
    case 3: return (x >> 7) | (x << 25);
    case 4: return ((x << 3) | (x >> 29)) ^ 0x305cu;
    case 5: return ((x << 7) + 0x5e59u) ^ (7u * x);
    default: return x;
    }
}

int solve_phase_6(uint64_t challenge, char *out, size_t cap) {
    uint32_t values[MAX_FIELDS] = {0};
    static const unsigned table[8] = {0, 4, 5, 1, 1, 3, 1, 2};
    uint32_t x = (uint32_t)(challenge >> 6) ^ (uint32_t)(challenge >> 32);
    uint32_t a = p6_op(table[(unsigned)challenge & 7u], x);
    uint32_t b = p6_op(table[(unsigned)((challenge >> 3) & 7u)], a ^ 0x802au);
    values[0] = b + 0x4d94u;
    return write_answer(out, cap, values, 1);
}

int solve_secret(uint64_t challenge, uint64_t context, char *out, size_t cap) {
    uint32_t a = (uint32_t)context & 3u;
    uint32_t chlo = (uint32_t)challenge;
    uint32_t chhi = (uint32_t)(challenge >> 32);
    uint32_t ctlo = (uint32_t)context;
    uint32_t cthi = (uint32_t)(context >> 32);
    uint32_t esi = chhi ^ chlo;
    uint32_t r8 = cthi ^ ctlo;
    uint32_t edi = esi ^ r8;
    uint32_t r9 = (0x65b3u * a) ^ (uint32_t)(context >> 16);
    uint32_t b = ((edi * 7u) + 0x65b3u) ^ 0x5c6du ^ r9;
    uint32_t edx = r8 + a + 0x5c6du + (esi >> 3);
    uint32_t c = b ^ edx;
    char line[128];
    memset(line, ' ', 32);
    int size = snprintf(line + 32, sizeof line - 32,
                        "OPEN %" PRIu32 " %" PRIu32 " %" PRIu32, a, b, c);
    if (size < 0 || (size_t)size >= sizeof line - 32) return 1;
    size_t len = 32 + (size_t)size;
    if (len + 1 > cap) return 1;
    memcpy(out, line, len);
    out[len] = '\0';
    return 0;
}
