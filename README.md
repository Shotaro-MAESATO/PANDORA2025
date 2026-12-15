# For PANDORA2025

**ROOT version:** 6.32.06

source /np1a/phanes/opt/root/6.32.06/bin/thisroot.sh

If you have saho account, you can decode the data as follows:

```bash
git clone https://github.com/Shotaro-MAESATO/PANDORA2025.git
make
ln -sf /np1a/v05/pandora/2025aug/d202510a/sakra/ridf_file ridf
./ana.sh 120
root root/run0120.root
```

`./ana.sh 0120` also accepts a zero-padded run number. The script runs
`make` and replaces the output file for that run. The trapezoidal filter
is enabled by default. Use `./ana.sh 120 --no-amax` to disable it.
Direct execution with `./deco.mpv ridf/run0120.ridf root/run0120.root`
also enables the filter. Append `--no-amax` or `false` to disable it.

`merge.C` keeps all NestDAQ events by default. Select `SAKRA_matched`
for events with a SAKRA match or `!SAKRA_matched` for unmatched events.
