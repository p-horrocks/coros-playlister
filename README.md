# Coros Playlister

Coros Playlister is a small Qt 6 desktop tool for managing MP3 files in the
`Music` directory of a mounted Coros watch.

The intended platform is Debian Linux. The watch mount should be selected as
the watch root directory, for example `/media/alice/ABCD-1234`; the application
will manage MP3 files under `/media/alice/ABCD-1234/Music`.

## Build

Install the Qt 6 development packages and CMake:

```sh
sudo apt install build-essential cmake qt6-base-dev
```

Build the application:

```sh
cmake -S . -B build
cmake --build build
```

Run it:

```sh
./build/coros-playlister
```

## Behavior

- The local list is read-only and shows MP3 files in the selected local
  directory.
- Drag MP3 files from the local list into the watch list to add them.
- Drag rows within the watch list to reorder them.
- Select watch rows and press Remove to remove them from the watch playlist.
- Press Apply Changes to rewrite the watch `Music` directory to match the
  visible watch list.

Local files are never modified. During apply, the desired watch playlist is
first staged in a temporary local directory, then current MP3 files in the
watch `Music` directory are replaced in the requested order. File timestamps are
also set in playlist order as a fallback hint for devices that sort by time.

