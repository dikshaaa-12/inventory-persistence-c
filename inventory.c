/* Inventory persistence: load, validate, save and reload CSV records. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_RECORDS 100
#define LINE_SIZE   128   /* longest line: LINE_SIZE - 1 characters */
#define ID_SIZE     10    /* "ITEM-0001" + '\0' */
#define NAME_SIZE   32
#define MAX_VALUE   1000000L
#define HEADER      "item_id,name,quantity,unit_price,stock"

typedef struct {
    char item_id[ID_SIZE];
    char name[NAME_SIZE];
    long quantity;
    long unit_price;
    long stock;
} Record;

typedef struct {
    Record items[MAX_RECORDS];
    size_t count;
} Inventory;

/* Returns 1 = line read, 0 = end of file, -1 = error (reason printed). */
static int read_line(FILE *f, char *buf, size_t size, const char *path, int line_no)
{
    size_t len = 0;
    int c;

    while ((c = fgetc(f)) != EOF && c != '\n') {
        if (c == '\0') {
            fprintf(stderr, "%s:%d: NUL byte in line\n", path, line_no);
            return -1;
        }
        if (len + 1 >= size) {
            fprintf(stderr, "%s:%d: line too long\n", path, line_no);
            return -1;
        }
        buf[len++] = (char)c;
    }
    if (ferror(f)) {
        fprintf(stderr, "%s: read error\n", path);
        return -1;
    }
    if (c == EOF && len == 0)
        return 0;
    if (len > 0 && buf[len - 1] == '\r')
        len--;
    buf[len] = '\0';
    return 1;
}

/* Digits only, 0..MAX_VALUE. */
static int parse_number(const char *s, long *out)
{
    long value = 0;

    if (*s == '\0')
        return 0;
    for (; *s != '\0'; s++) {
        if (*s < '0' || *s > '9')
            return 0;
        value = value * 10 + (*s - '0');
        if (value > MAX_VALUE)
            return 0;
    }
    *out = value;
    return 1;
}

static int valid_id(const char *s)
{
    return strlen(s) == ID_SIZE - 1 && strncmp(s, "ITEM-", 5) == 0 &&
           strspn(s + 5, "0123456789") == 4;
}

/* Splits one line into a record. Returns NULL on success, else the reason. */
static const char *parse_record(char *line, Record *r)
{
    char *field[5];
    int n = 1;
    char *p;

    field[0] = line;
    for (p = line; *p != '\0'; p++) {
        if (*p == ',') {
            if (n == 5)
                return "too many fields";
            *p = '\0';
            field[n++] = p + 1;
        }
    }
    if (n != 5)
        return "too few fields";
    if (!valid_id(field[0]))
        return "item_id must look like ITEM-0001";
    if (field[1][0] == '\0')
        return "name is missing";
    if (strlen(field[1]) >= NAME_SIZE)
        return "name is longer than 31 characters";
    if (!parse_number(field[2], &r->quantity))
        return "quantity must be a whole number from 0 to 1000000";
    if (!parse_number(field[3], &r->unit_price))
        return "unit_price must be a whole number from 0 to 1000000";
    if (!parse_number(field[4], &r->stock))
        return "stock must be a whole number from 0 to 1000000";

    /* lengths were checked above, so these copies fit */
    strcpy(r->item_id, field[0]);
    strcpy(r->name, field[1]);
    return NULL;
}

static int load_stream(FILE *f, const char *path, Inventory *inv)
{
    char line[LINE_SIZE];
    int line_no = 1;
    int status = read_line(f, line, sizeof line, path, line_no);

    if (status < 0)
        return -1;
    if (status == 0) {
        fprintf(stderr, "%s: file is empty\n", path);
        return -1;
    }
    if (strcmp(line, HEADER) != 0) {
        fprintf(stderr, "%s:1: header must be %s\n", path, HEADER);
        return -1;
    }
    while ((status = read_line(f, line, sizeof line, path, ++line_no)) == 1) {
        Record r;
        const char *reason;
        size_t i;

        if (inv->count == MAX_RECORDS) {
            fprintf(stderr, "%s:%d: more than %d records\n", path, line_no, MAX_RECORDS);
            return -1;
        }
        reason = parse_record(line, &r);
        if (reason != NULL) {
            fprintf(stderr, "%s:%d: %s\n", path, line_no, reason);
            return -1;
        }
        for (i = 0; i < inv->count; i++) {
            if (strcmp(inv->items[i].item_id, r.item_id) == 0) {
                fprintf(stderr, "%s:%d: duplicate item_id %s\n", path, line_no, r.item_id);
                return -1;
            }
        }
        inv->items[inv->count++] = r;
    }
    if (status < 0)
        return -1;
    if (inv->count == 0) {
        fprintf(stderr, "%s: no records after header\n", path);
        return -1;
    }
    return 0;
}

static int load_inventory(const char *path, Inventory *inv)
{
    FILE *f = fopen(path, "rb");
    int result;

    inv->count = 0;
    if (f == NULL) {
        fprintf(stderr, "%s: cannot open: %s\n", path, strerror(errno));
        return -1;
    }
    result = load_stream(f, path, inv);
    if (fclose(f) != 0) {
        fprintf(stderr, "%s: close failed\n", path);
        return -1;
    }
    return result;
}

/* Writes to a temporary file first, so a failed write keeps the old output. */
static int save_inventory(const char *path, const Inventory *inv)
{
    char temp[FILENAME_MAX];
    FILE *f;
    size_t i;
    int failed;
    int n = snprintf(temp, sizeof temp, "%s.tmp", path);

    if (n < 0 || (size_t)n >= sizeof temp) {
        fprintf(stderr, "output path is too long\n");
        return -1;
    }
    f = fopen(temp, "wb");
    if (f == NULL) {
        fprintf(stderr, "%s: cannot create: %s\n", temp, strerror(errno));
        return -1;
    }
    failed = fprintf(f, "%s\r\n", HEADER) < 0;
    for (i = 0; !failed && i < inv->count; i++) {
        const Record *r = &inv->items[i];
        failed = fprintf(f, "%s,%s,%ld,%ld,%ld\r\n", r->item_id, r->name,
                         r->quantity, r->unit_price, r->stock) < 0;
    }
    if (fflush(f) != 0)
        failed = 1;
    if (fclose(f) != 0)
        failed = 1;
    if (failed) {
        fprintf(stderr, "%s: write failed\n", temp);
        remove(temp);
        return -1;
    }
#ifdef _WIN32
    remove(path);   /* Windows rename() cannot replace an existing file */
#endif
    if (rename(temp, path) != 0) {
        fprintf(stderr, "%s: rename failed: %s\n", path, strerror(errno));
        remove(temp);
        return -1;
    }
    return 0;
}

static int same_inventory(const Inventory *a, const Inventory *b)
{
    size_t i;

    if (a->count != b->count)
        return 0;
    for (i = 0; i < a->count; i++) {
        const Record *x = &a->items[i];
        const Record *y = &b->items[i];
        if (strcmp(x->item_id, y->item_id) != 0 || strcmp(x->name, y->name) != 0 ||
            x->quantity != y->quantity || x->unit_price != y->unit_price ||
            x->stock != y->stock)
            return 0;
    }
    return 1;
}

int main(int argc, char *argv[])
{
    static Inventory original, reloaded;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <input.csv> <output.csv>\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (load_inventory(argv[1], &original) != 0)
        return EXIT_FAILURE;
    printf("Loaded %zu records from %s\n", original.count, argv[1]);

    if (save_inventory(argv[2], &original) != 0)
        return EXIT_FAILURE;
    printf("Saved %zu records to %s\n", original.count, argv[2]);

    if (load_inventory(argv[2], &reloaded) != 0)
        return EXIT_FAILURE;
    if (!same_inventory(&original, &reloaded)) {
        fprintf(stderr, "Verification failed: reloaded records differ\n");
        return EXIT_FAILURE;
    }
    printf("Reloaded %zu records: all fields match\n", reloaded.count);
    return EXIT_SUCCESS;
}
