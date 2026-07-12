# findbig

Walks a directory tree and prints the N largest files.

## Overview

`du`/`dirsize` answer "which directory is big"; this answers "which
individual file is big", which is the more useful question when one stray
log file or core dump is eating the disk rather than a directory being
genuinely full of many medium files.

## Install

```
make
```

## Usage

```
./findbig [directory] [-n N] [--min-size BYTES]
```

`directory` defaults to the current directory. `-n` defaults to 20.

## Example

```
$ ./findbig ~ -n 5
2.1G	/home/user/Videos/screen-recording.mp4
890.4M	/home/user/Downloads/dataset.zip
340.2M	/home/user/.cache/some-app/blob.bin
```

## Notes

- Symlinked files are not followed -- a symlink into another tree (or a
  self-referencing loop) would otherwise double-count or hang.
- Permission-denied directories are skipped rather than aborting the
  whole walk.

## License

MIT, see `LICENSE`.
