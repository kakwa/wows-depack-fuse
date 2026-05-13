# wows-depack-fuse

FUSE filesystem for World of Warships resource archives, powered by [wows-depack](https://github.com/kakwa/wows-depack).

Mount a WoWs `.idx`/`.pkg` archive tree as a read-only filesystem and browse or copy files with any standard tool.

## Dependencies

| Dependency | Package (Debian/Ubuntu) |
|------------|------------------------|
| libfuse3   | `libfuse3-dev`         |
| wows-depack | build & install from source |
| cmake ≥ 3.12 | `cmake`             |

Install FUSE3:
```sh
apt install libfuse3-dev fuse3
```

Build and install wows-depack first:
```sh
git clone https://github.com/kakwa/wows-depack
cd wows-depack && mkdir build && cd build
cmake .. && make && sudo make install
```

## Build

```sh
git clone https://github.com/kakwa/wows-depack-fuse
cd wows-depack-fuse
mkdir build && cd build
cmake ..
make
sudo make install          # installs to /usr/local/bin/wows-fuse
```

Debug build:
```sh
cmake .. -DDEBUG=ON
```

## Usage

```
wows-fuse [options] <mountpoint> [FUSE options]

Index source (one required):
  -i <file>           Single .idx file to parse
  --index=<file>      Same as -i
  -I <dir>            Directory containing .idx files
  --index-dir=<dir>   Same as -I
  -W <dir>            World of Warships base directory
  --wows-dir=<dir>    Same as -W (auto-detects latest idx dir)

General options:
  -h, --help          Show this help message
  -f                  Run in foreground (FUSE)
  -d                  FUSE debug output (implies -f)
  -s                  Single-threaded mode (FUSE)
```

### Examples

Mount using a directory of index files:
```sh
mkdir /tmp/wows
wows-fuse -I /path/to/WoWs/bin/GameParams/res_packages /tmp/wows
ls /tmp/wows
```

Mount using the WoWs base directory (auto-selects the latest index dir):
```sh
wows-fuse -W /path/to/WorldOfWarships /tmp/wows
```

Mount a single index file in the foreground for debugging:
```sh
wows-fuse -i system_data.idx /tmp/wows -f
```

Unmount:
```sh
fusermount3 -u /tmp/wows
```

### Extracting files

Once mounted, use standard tools:

```sh
# List contents
ls -lR /tmp/wows

# Copy a single file
cp /tmp/wows/content/GameParams.data .

# Sync entire archive to disk
rsync -av /tmp/wows/ ./extracted/
```

## How it works

On startup the program parses the requested `.idx` files into an in-memory inode tree using the wows-depack library.  When a file is opened, the compressed payload is read from the corresponding `.pkg` file and decompressed into a memory buffer (via `open_memstream`).  Subsequent `read` calls are served from that buffer.  The buffer is freed when the file is closed.

Directories are served directly from the in-memory tree with no buffering.

## Limitations

- Read-only: writes are not supported.
- No timestamps or ownership metadata (all files appear with mode `0444`, all directories `0555`).
