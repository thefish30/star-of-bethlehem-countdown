# Star of Bethlehem Countdown

Large serif time, exact days and hours countdown to Christmas, a cross-shaped Star of Bethlehem, a color-coded battery bar across the bottom, and falling snow when you shake your wrist.

**Supported platforms:** Pebble Time 2 (`emery`) and Pebble Round 2 (`gabbro`)

**Pebble Appstore:** https://apps.repebble.com/94ca20941e6643668dfda6fe

**Rebble Appstore:** https://apps.rebble.io/en_US/application/6b274689bb67910009ef07b4


## Screenshots

| Pebble Time 2 | Pebble Time 2, snow |
|---|---|
| ![Pebble Time 2](screenshots/shot-emery.png) | ![Pebble Time 2 with snow](screenshots/snow-emery.png) |

| Pebble Round 2 | Pebble Round 2, snow |
|---|---|
| ![Pebble Round 2](screenshots/shot-gabbro.png) | ![Pebble Round 2 with snow](screenshots/snow-gabbro.png) |

## Build

```
pebble build
```

The countdown logic has a small host-side test in `test/host_test.c`:

```
cc -o test/host_test test/host_test.c && ./test/host_test
```
