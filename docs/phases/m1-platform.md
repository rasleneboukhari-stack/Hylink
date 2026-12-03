# M1 — Platform (v0.1-platform)

Buildroot image for QEMU aarch64, built from this repository's `br2-external` tree.

## Build and boot

```sh
git clone --depth 1 --branch 2026.02.3 https://gitlab.com/buildroot.org/buildroot.git ~/buildroot
cd ~/buildroot
make O=$HOME/hylink-out/qemu BR2_EXTERNAL=$PWD/../CLionProjects/hylink/br2-external qemu_aarch64_hylink_defconfig
cd ~/hylink-out/qemu && nice -n 15 make BR2_JLEVEL=6
~/CLionProjects/hylink/br2-external/board/qemu-aarch64/start-qemu.sh
ssh -p 2222 root@127.0.0.1          # key from ~/.ssh/id_ed25519.pub (HYLINK_SSH_PUBKEY to override)
```

`BR2_JLEVEL=6`: building with all cores on a 13 GB laptop made the machine unresponsive.

## What was checked

- Boots to SSH in about 9 s (TCG emulation, no KVM); `systemctl is-system-running` → `running`.
- Kernel 6.18.7; Bootlin aarch64 glibc toolchain 2025.08-1 (gcc 15, headers 5.15).
- Present: ip/tc (iproute2), ethtool, ptp4l, phc2sys, iperf3, tcpdump, i2c-tools, gpioset, iw, gdbserver.
- Qdiscs: taprio, cbs, etf, netem accepted. VLAN with egress-qos-map, netns, veth work.
- Modules: `i2c-stub chip_addr=0x48` (register write/read verified), `gpio-sim`, `mac80211_hwsim`.
- SSH: key only (`dropbear -s`); serial console login as root without password.

## Known limits

- taprio needs a multi-queue device. QEMU's virtio-net (mmio) has one queue, so taprio on `eth0`
  fails with "Operation not supported"; it works on `veth ... numtxqueues 4`.
- ptp4l/phc2sys are installed but disabled (`/etc/systemd/system-preset/50-hylink.preset`);
  start them explicitly for measurements.
- Image size 256 MB, about 61 MB used.
