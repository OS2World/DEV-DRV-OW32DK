/* rttest.c - test of kit\ow32rt.c as an ordinary program (GCC): compares it with the C library.
   The driver links the same source file, compiled by Open Watcom. */
#include <stdio.h>
#include <string.h>
#include "../../../kit/ow32rt.c"

static int bad, done;

#define SAME(size, ...) do {                                                          \
        char a[128], b[128]; int x, y;                                                \
        memset(a, '#', sizeof a); memset(b, '#', sizeof b);                           \
        x = ow32_snprintf(a, size, __VA_ARGS__); y = snprintf(b, size, __VA_ARGS__);  \
        done++;                                                                       \
        if (x != y || memcmp(a, b, sizeof a)) {                                       \
            bad++; printf("  <<< BAD line %d: \"%.40s\" (%d) / \"%.40s\" (%d)\n", __LINE__, a, x, b, y); } \
    } while (0)

#define CHECK(c) do { done++; if (!(c)) { bad++; printf("  <<< BAD line %d: %s\n", __LINE__, #c); } } while (0)

int main(void)
{
    char a[64], b[64];
    int i;

    SAME(128, "plain text");
    SAME(128, "%d %d %d", 0, 12345, -12345);
    SAME(128, "%d %d", 2147483647, (int)0x80000000);
    SAME(128, "%i|%5d|%-5d|%05d|%05d", 7, 42, 42, 42, -42);
    SAME(128, "%u %u", 0u, 4294967295u);
    SAME(128, "%lu %ld %lx %lX", 4000000000ul, -5l, 0xDEADBEEFul, 0xDEADBEEFul);
    SAME(128, "%x %X %08X %-8x|", 255u, 255u, 0x1234u, 0x1234u);
    SAME(128, "%c%c%c|%3c|%-3c|", 'a', 'b', 'c', 'x', 'y');
    SAME(128, "%s|%10s|%-10s|", "abc", "abc", "abc");
    SAME(128, "%.2s|%.0s|%.10s|%6.2s|", "abcdef", "abcdef", "abc", "abcdef");
    SAME(128, "%*d|%-*d|%*d|", 6, 3, 6, 3, -6, 3);
    SAME(128, "%.*s|", 3, "abcdef");
    SAME(128, "100%% sure %d%%", 50);
    SAME(8, "cut off here %d", 123456);
    SAME(1, "nothing fits");
    SAME(0, "size zero %d", 1);

    CHECK(ow32_memset(a, 7, 10) == a && a[0] == 7 && a[9] == 7);
    for (i = 0; i < 32; i++) a[i] = b[i] = (char)i;
    ow32_memmove(a + 3, a, 20); memmove(b + 3, b, 20);
    CHECK(!memcmp(a, b, 32));
    ow32_memmove(a, a + 5, 20); memmove(b, b + 5, 20);
    CHECK(!memcmp(a, b, 32));
    CHECK(ow32_memcpy(a, "hello", 6) == a && !strcmp(a, "hello"));
    CHECK(ow32_memcmp("abc", "abc", 3) == 0 && ow32_memcmp("abc", "abd", 3) < 0 && ow32_memcmp("b", "a", 1) > 0);
    CHECK(ow32_strlen("") == 0 && ow32_strlen("four") == 4);
    CHECK(ow32_strcmp("a", "a") == 0 && ow32_strcmp("a", "ab") < 0 && ow32_strcmp("b", "a") > 0);
    CHECK(ow32_strncmp("abcx", "abcy", 3) == 0 && ow32_strncmp("abcx", "abcy", 4) < 0);
    CHECK(ow32_strchr("hello", 'l') != 0 && !strcmp(ow32_strchr("hello", 'l'), "llo"));
    CHECK(ow32_strchr("hello", 'z') == 0 && *ow32_strchr("hello", 0) == 0);
    CHECK(ow32_strlcpy(a, "abcdef", 4) == 6 && !strcmp(a, "abc"));
    CHECK(ow32_strlcpy(a, "ab", sizeof a) == 2 && !strcmp(a, "ab"));
    ow32_snprintf(a, sizeof a, "%p", (void *)0x1A2B);
    CHECK(!strcmp(a, "00001a2b"));

    printf("RESULT: %s (%d checks, %d bad)\n", bad ? "BAD" : "all good", done, bad);
    return bad ? 1 : 0;
}
