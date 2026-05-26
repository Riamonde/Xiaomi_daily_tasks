# U2P I2C quick diagnostics

Run on U2P:

```bash
cd /root/u2p_screen_control
python3 tools/i2c_probe.py
```

Expected E3 curtain address is one of:

```text
0x1C 0x1D 0x1E 0x1F
```

If E1/E2 appear but E3 does not:

1. Check whether E3 is powered and stacked/connected correctly.
2. Check whether E3 address jumpers/dial switches changed its address.
3. Try running as root or with sudo if `/dev/i2c-*` permissions fail.
4. If E3 appears on a different bus from E1/E2, current `app.py` supports that after the latest fix.
