/* The game's data layer: SC3.EXE -> relocated image -> dat_0XXXXXX pointers. */
#include "sc3/sc3_data.h"

#include <stdio.h>
#include <string.h>

static int path_is_dir(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (f != NULL) {
        fclose(f);
        return 0;
    }
    return 1;                                   /* not a readable file: treat as a directory */
}

int sc3_data_open(sc3_data *d, const char *exe_or_dir, char *err, size_t errcap)
{
    char candidate[SC3_PATH_MAX];
    const char *try_paths[4];
    int tries = 0;
    int i;
    int rc = -1;

    if (d == NULL)
        return -1;
    memset(d, 0, sizeof(*d));
    if (exe_or_dir == NULL || exe_or_dir[0] == '\0') {
        if (err && errcap)
            snprintf(err, errcap, "no SC3.EXE given");
        return -1;
    }

    try_paths[tries++] = exe_or_dir;
    if (path_is_dir(exe_or_dir)) {
        if (sc3_path_join(candidate, sizeof(candidate), exe_or_dir, "SC3.EXE") >= 0)
            try_paths[tries++] = candidate;
    }

    for (i = 0; i < tries; i++) {
        if (!sc3_file_exists(try_paths[i]))
            continue;
        if (sc3_le_load(try_paths[i], &d->le, err, errcap) == 0) {
            snprintf(d->exe_path, sizeof(d->exe_path), "%s", try_paths[i]);
            rc = 0;
            break;
        }
    }
    if (rc != 0) {
        if (err && errcap && err[0] == '\0')
            snprintf(err, errcap, "SC3.EXE not found at %s", exe_or_dir);
        return -1;
    }

    if (d->le.object_count < 2) {
        if (err && errcap)
            snprintf(err, errcap, "%s: expected a code and a data object", d->exe_path);
        sc3_data_close(d);
        return -1;
    }

    d->code = d->le.objects[0].mem;
    d->code_base = d->le.objects[0].base;
    d->code_size = d->le.objects[0].vsize;
    d->blob = d->le.objects[1].mem;
    d->blob_base = d->le.objects[1].base;
    d->blob_size = d->le.objects[1].vsize;
    return 0;
}

void sc3_data_close(sc3_data *d)
{
    if (d == NULL)
        return;
    sc3_le_free(&d->le);
    memset(d, 0, sizeof(*d));
}

void *sc3_data_at(const sc3_data *d, uint32_t va)
{
    if (d == NULL || d->blob == NULL)
        return NULL;
    if (va < d->blob_base || va >= d->blob_base + d->blob_size)
        return NULL;
    return (void *)(d->blob + (va - d->blob_base));
}

void *sc3_data_at_n(const sc3_data *d, uint32_t va, size_t n)
{
    if (d == NULL || d->blob == NULL)
        return NULL;
    if (va < d->blob_base || n > (size_t)(d->blob_base + d->blob_size - va))
        return NULL;
    return (void *)(d->blob + (va - d->blob_base));
}

const int32_t *sc3_data_int_table(const sc3_data *d, uint32_t va, int count)
{
    if (count <= 0)
        return NULL;
    return (const int32_t *)sc3_data_at_n(d, va, (size_t)count * sizeof(int32_t));
}

const void *sc3_data_code_at(const sc3_data *d, uint32_t va, size_t n)
{
    if (d == NULL || d->code == NULL)
        return NULL;
    if (va < d->code_base || n > (size_t)(d->code_base + d->code_size - va))
        return NULL;
    return d->code + (va - d->code_base);
}

void sc3_data_describe(const sc3_data *d, char *out, size_t cap)
{
    if (out == NULL || cap == 0)
        return;
    if (d == NULL || d->blob == NULL) {
        snprintf(out, cap, "no data image loaded");
        return;
    }
    snprintf(out, cap,
             "%s: code %06X-%06X (%u bytes), data %06X-%06X (%u bytes), "
             "entry %06X, %u fixups (%u rel32), %u skipped, %u bad",
             d->exe_path,
             (unsigned)d->code_base, (unsigned)(d->code_base + d->code_size),
             (unsigned)d->code_size,
             (unsigned)d->blob_base, (unsigned)(d->blob_base + d->blob_size),
             (unsigned)d->blob_size,
             (unsigned)d->le.entry_va,
             (unsigned)d->le.fixup_count, (unsigned)d->le.rel32_count,
             (unsigned)d->le.fixup_skipped, (unsigned)d->le.fixup_bad);
}
