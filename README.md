# wows-depack-fuse

FUSE filesystem for World of Warships res `.idx`/`.pkg` archives.

## Build

```sh
# deps
sudo apt install libfuse3-dev fuse3 cmake zlib1g-dev libpcre2-dev clang

# recovery, including subomdule
git clone --recurse-submodules https://github.com/wows-tools/wows-depack-fuse
cd wows-depack-fuse

# Build
cmake . && make
```


## Usage

Help:
```sh
./wows --help
```

Mount
```sh
mkdir /tmp/wows
./wows-fuse -W /path/to/World\ Of\ Warships /tmp/wows   # WoWs base dir
```
