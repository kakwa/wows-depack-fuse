#define FUSE_USE_VERSION 31

#include <fuse3/fuse.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <wows-depack.h>

/* WOWS_INODE_TYPE values (documented in wows-depack.h WOWS_STAT comments) */
#define WOWS_INODE_TYPE_DIR  0
#define WOWS_INODE_TYPE_FILE 1

struct wows_fuse_config {
    char *index_file;
    char *index_dir;
    char *wows_dir;
    int show_help;
};

struct wows_fuse_state {
    WOWS_CONTEXT *ctx;
};

/* Per-open-file handle: decompressed content cached until release */
struct wows_file_handle {
    char  *data;
    size_t size;
};

#define WOWS_OPT(t, p) { t, offsetof(struct wows_fuse_config, p), 1 }

static const struct fuse_opt wows_fuse_opts[] = {
    WOWS_OPT("-i %s",          index_file),
    WOWS_OPT("--index=%s",     index_file),
    WOWS_OPT("-I %s",          index_dir),
    WOWS_OPT("--index-dir=%s", index_dir),
    WOWS_OPT("-W %s",          wows_dir),
    WOWS_OPT("--wows-dir=%s",  wows_dir),
    WOWS_OPT("-h",             show_help),
    WOWS_OPT("--help",         show_help),
    FUSE_OPT_END
};

static inline struct wows_fuse_state *get_state(void)
{
    return fuse_get_context()->private_data;
}

static int wows_fuse_getattr(const char *path, struct stat *st,
                             struct fuse_file_info *fi)
{
    (void)fi;
    WOWS_CONTEXT *ctx = get_state()->ctx;

    memset(st, 0, sizeof(*st));

    if (strcmp(path, "/") == 0) {
        st->st_mode  = S_IFDIR | 0555;
        st->st_nlink = 2;
        return 0;
    }

    WOWS_STAT wstat;
    int ret = wows_stat_path(ctx, (char *)path, &wstat);
    if (ret != 0)
        return -ENOENT;

    if (wstat.type == WOWS_INODE_TYPE_DIR) {
        st->st_mode  = S_IFDIR | 0555;
        st->st_nlink = 2;
    } else {
        st->st_mode  = S_IFREG | 0444;
        st->st_nlink = 1;
        st->st_size  = wstat.size;
    }

    return 0;
}

static int wows_fuse_readdir(const char *path, void *buf,
                              fuse_fill_dir_t filler, off_t offset,
                              struct fuse_file_info *fi,
                              enum fuse_readdir_flags flags)
{
    (void)offset;
    (void)fi;
    (void)flags;
    WOWS_CONTEXT *ctx = get_state()->ctx;

    filler(buf, ".",  NULL, 0, 0);
    filler(buf, "..", NULL, 0, 0);

    int    entry_count = 0;
    char **entries     = NULL;
    int    ret = wows_readdir(ctx, (char *)path, &entry_count, &entries);
    if (ret != 0)
        return -ENOENT;

    for (int i = 0; i < entry_count; i++) {
        filler(buf, entries[i], NULL, 0, 0);
        free(entries[i]);
    }
    free(entries);

    return 0;
}

static int wows_fuse_open(const char *path, struct fuse_file_info *fi)
{
    WOWS_CONTEXT *ctx = get_state()->ctx;

    if ((fi->flags & O_ACCMODE) != O_RDONLY)
        return -EACCES;

    WOWS_STAT wstat;
    int ret = wows_stat_path(ctx, (char *)path, &wstat);
    if (ret != 0)
        return -ENOENT;
    if (wstat.type != WOWS_INODE_TYPE_FILE)
        return -EISDIR;

    struct wows_file_handle *fh = malloc(sizeof(*fh));
    if (!fh)
        return -ENOMEM;

    fh->data = NULL;
    fh->size = 0;

    FILE *memfp = open_memstream(&fh->data, &fh->size);
    if (!memfp) {
        free(fh);
        return -EIO;
    }

    ret = wows_extract_file_fp(ctx, (char *)path, memfp);
    fclose(memfp);

    if (ret != 0) {
        free(fh->data);
        free(fh);
        return -EIO;
    }

    fi->fh = (uint64_t)(uintptr_t)fh;
    return 0;
}

static int wows_fuse_read(const char *path, char *buf, size_t size,
                          off_t offset, struct fuse_file_info *fi)
{
    (void)path;
    struct wows_file_handle *fh = (struct wows_file_handle *)(uintptr_t)fi->fh;

    if (offset >= (off_t)fh->size)
        return 0;

    size_t avail   = fh->size - (size_t)offset;
    size_t to_copy = size < avail ? size : avail;
    memcpy(buf, fh->data + offset, to_copy);
    return (int)to_copy;
}

static int wows_fuse_release(const char *path, struct fuse_file_info *fi)
{
    (void)path;
    struct wows_file_handle *fh = (struct wows_file_handle *)(uintptr_t)fi->fh;
    free(fh->data);
    free(fh);
    return 0;
}

static void *wows_fuse_init(struct fuse_conn_info *conn,
                            struct fuse_config *cfg)
{
    (void)conn;
    /* allow kernel to cache file content between open/release */
    cfg->kernel_cache = 1;
    return fuse_get_context()->private_data;
}

static const struct fuse_operations wows_ops = {
    .getattr = wows_fuse_getattr,
    .readdir = wows_fuse_readdir,
    .open    = wows_fuse_open,
    .read    = wows_fuse_read,
    .release = wows_fuse_release,
    .init    = wows_fuse_init,
};

static void print_usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s [options] <mountpoint> [FUSE options]\n"
        "\n"
        "Index source (one required):\n"
        "  -i <file>           Single .idx file to parse\n"
        "  --index=<file>      Same as -i\n"
        "  -I <dir>            Directory containing .idx files\n"
        "  --index-dir=<dir>   Same as -I\n"
        "  -W <dir>            World of Warships base directory\n"
        "  --wows-dir=<dir>    Same as -W (auto-detects latest idx dir)\n"
        "\n"
        "General options:\n"
        "  -h, --help          Show this help message\n"
        "  -f                  Run in foreground (FUSE)\n"
        "  -d                  FUSE debug output (implies -f)\n"
        "  -s                  Single-threaded mode (FUSE)\n"
        "\n"
        "Examples:\n"
        "  %s -I /path/to/res_packages /mnt/wows\n"
        "  %s -W /path/to/WoWs         /mnt/wows\n"
        "  %s -i system_data.idx       /mnt/wows -f\n"
        "\n",
        prog, prog, prog, prog);
}

int main(int argc, char *argv[])
{
    struct fuse_args        args = FUSE_ARGS_INIT(argc, argv);
    struct wows_fuse_config cfg  = {0};

    if (fuse_opt_parse(&args, &cfg, wows_fuse_opts, NULL) == -1)
        return 1;

    if (cfg.show_help) {
        print_usage(argv[0]);
        /* also print FUSE's own help */
        fuse_opt_add_arg(&args, "--help");
        args.argv[0][0] = '\0';
        fuse_main(args.argc, args.argv, &wows_ops, NULL);
        fuse_opt_free_args(&args);
        return 0;
    }

    if (!cfg.index_file && !cfg.index_dir && !cfg.wows_dir) {
        fprintf(stderr, "Error: specify an index source with -i, -I, or -W\n\n");
        print_usage(argv[0]);
        fuse_opt_free_args(&args);
        return 1;
    }

    WOWS_CONTEXT *ctx = wows_init_context(WOWS_NO_DEBUG);
    if (!ctx) {
        fprintf(stderr, "Error: failed to initialize wows-depack context\n");
        fuse_opt_free_args(&args);
        return 1;
    }

    int ret = 0;

    if (cfg.wows_dir) {
        char *idx_dir = NULL;
        ret = wows_get_latest_idx_dir(cfg.wows_dir, &idx_dir);
        if (ret != 0) {
            char *err = wows_error_string(ret, ctx);
            fprintf(stderr, "Error finding index dir in '%s': %s\n",
                    cfg.wows_dir, err);
            free(err);
            wows_free_context(ctx);
            fuse_opt_free_args(&args);
            return 1;
        }
        ret = wows_parse_index_dir(idx_dir, ctx);
        free(idx_dir);
    } else if (cfg.index_dir) {
        ret = wows_parse_index_dir(cfg.index_dir, ctx);
    } else {
        ret = wows_parse_index_file(cfg.index_file, ctx);
    }

    if (ret != 0) {
        char *err = wows_error_string(ret, ctx);
        fprintf(stderr, "Error parsing index: %s\n", err);
        free(err);
        wows_free_context(ctx);
        fuse_opt_free_args(&args);
        return 1;
    }

    struct wows_fuse_state state = { .ctx = ctx };
    ret = fuse_main(args.argc, args.argv, &wows_ops, &state);

    wows_free_context(ctx);
    fuse_opt_free_args(&args);
    return ret;
}
