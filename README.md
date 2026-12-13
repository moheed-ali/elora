# ELoRa — selective downlink jamming for LoRaWAN

This fork of [ELoRa](https://github.com/nondetalle/elora) adds a **selective downlink jamming** model for the ns-3 LoRaWAN emulator, used to study how an attacker that targets downlink frames (ACKs, MAC commands, ADR) degrades LoRaWAN performance.

It accompanies the paper [*Evaluating the Impact of Selective Downlink Jamming on LoRaWAN Performance*](https://doi.org/10.1109/NCA71379.2026.00042) (IEEE NCA 2026). See [Citation](#citation).

ELoRa itself is an in-depth, real-time LoRaWAN traffic emulator that forwards UDP-encapsulated traffic to a real [ChirpStack](https://www.chirpstack.io/) or [The Things Stack](https://www.thethingsindustries.com/docs/) server, which sees it as a real network. For the full emulator documentation, see the [upstream repository](https://github.com/nondetalle/elora).

## The jamming model

A **jammer (rogue) gateway** runs the `AtkForwarder` application and a dedicated `GatewayLorawanMacAttacker` MAC. It overhears uplinks and, for devices whose address matches the configured **target prefixes**, transmits in the victim's RX1 and RX2 windows so the jamming signal collides with the legitimate downlink at the end device. This lets you measure the effect of lost downlinks on reliability, retransmissions, ADR convergence, and energy.

New files:

| File | Role |
| --- | --- |
| `model/app/attacker-forwarder.{h,cc}` | `AtkForwarder`: overhears uplinks, schedules jamming in RX1/RX2 |
| `model/mac/gateway-lorawan-mac-attacker.{h,cc}` | `GatewayLorawanMacAttacker`: jammer MAC, transmits at max power |
| `helper/attacker-forwarder-helper.{h,cc}` | `AtkForwarderHelper`: installs the jammer on nodes |
| `examples/elora-jamming-example.cc` | Reproduces the paper's scenario |

The jammer is configured through the `AtkForwarder` attribute `TargetPrefixes`, a comma-separated list of DevAddr prefixes to jam (e.g. `"88 88,01 00"`).

## Installation

Install the `libcurl` development library (`libcurl4-gnutls-dev` on Ubuntu, `curl-dev` on Alpine). Then clone ns-3, clone this repository into `contrib/elora`, and check out the matching ns-3 release (currently **ns-3.49**, see [`NS3-VERSION`](NS3-VERSION)):

```bash
git clone https://gitlab.com/nsnam/ns-3-dev.git && cd ns-3-dev &&
git clone https://github.com/moheed-ali/elora.git contrib/elora &&
tag=$(< contrib/elora/NS3-VERSION) && tag=${tag#release } && git checkout $tag -b $tag
```

From the `ns-3-dev` directory, configure and build:

```bash
./ns3 configure -d debug --enable-examples --enable-tests &&
./ns3 build
```

`elora` extends the original ns-3 `lorawan` module, so the two conflict if built together. If `lorawan` is also present, run `./ns3 clean` and add `--enable-modules "elora;tap-bridge;csma"` to the configure command.

## Running the jamming example

```bash
# List all options
./ns3 run "elora-jamming-example --help"

# Run against a server, jamming devices whose DevAddr starts with "88 88"
./ns3 run --enable-sudo "elora-jamming-example --targets='88 88' --jammers=1 --devices=100"
```

The example sets up a legitimate gateway forwarding to The Things Stack, plus one or more jammer gateways. Provide the server API token via `--token` or the `THE_THINGS_STACK_API_TOKEN_FILE` environment variable. Emulation examples open a TAP device, hence `--enable-sudo`.

To run against **ChirpStack** instead, switch the registration from `TheThingsStackHelper` to `ChirpStackHelper` (as in `elora-cs-example`) — the two servers have different registration APIs, so repointing `--apiAddr`/`--apiPort` alone is not enough.

## Citation

If you use the jamming model, please cite:

> M. A. Kayani, A. Aimi, S. Rovedakis and V. Conan, "Evaluating the Impact of Selective Downlink Jamming on LoRaWAN Performance," *2026 24th IEEE International Symposium on Network Computing and Applications (NCA)*, Syracuse, Italy, 2026, pp. 259-266, doi: [10.1109/NCA71379.2026.00042](https://doi.org/10.1109/NCA71379.2026.00042).

```bibtex
@inproceedings{kayani2026jamming,
  author    = {Kayani, Moheed Ali and Aimi, Alessandro and Rovedakis, St{\'e}phane and Conan, Vania},
  title     = {Evaluating the Impact of Selective Downlink Jamming on {LoRaWAN} Performance},
  booktitle = {2026 24th IEEE International Symposium on Network Computing and Applications (NCA)},
  address   = {Syracuse, Italy},
  year      = {2026},
  pages     = {259--266},
  doi       = {10.1109/NCA71379.2026.00042}
}
```

This work builds on ELoRa. Related publications:

* A. Aimi, S. Rovedakis, F. Guillemin and S. Secci, "ELoRa: End-to-end Emulation of Massive IoT LoRaWAN Infrastructures," *NOMS 2023 - IEEE/IFIP Network Operations and Management Symposium*, Miami, FL, USA, 2023, pp. 1-3, doi: [10.1109/NOMS56928.2023.10154373](https://doi.org/10.1109/NOMS56928.2023.10154373).
* C. F. Hernandez, O. Iova and F. Valois, "Downlink Scheduling in LoRaWAN: ChirpStack vs The Things Stack," *2024 IEEE Latin-American Conference on Communications (LATINCOM)*, Medellin, Colombia, 2024, pp. 1-6, doi: [10.1109/LATINCOM62985.2024.10770676](https://doi.org/10.1109/LATINCOM62985.2024.10770676).

## Credits & license

ELoRa was created by Alessandro Aimi at Orange (code copyright 2022-2023 Orange); the selective downlink jamming model is by Moheed Ali Kayani. Licensed under the GNU GPLv2, the same license as ns-3 — see [LICENSE](LICENSE). For help, open an [issue](https://github.com/moheed-ali/elora/issues).
