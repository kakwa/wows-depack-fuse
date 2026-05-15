# wows-fuse

FUSE filesystem to mount and explore World of Warships res `.idx`/`.pkg` packages.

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
mkdir ./mnt_ponnt_wows
./wows-fuse -W /path/to/World\ Of\ Warships ./mnt_ponnt_wows   # WoWs base dir
```
