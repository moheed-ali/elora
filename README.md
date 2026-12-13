# ELoRa: an end-to-end emulator for LoRaWAN server stacks, with selective downlink jamming

> **Just want to try it?** Use the [emulator image with Docker Compose](https://github.com/nondetalle/elora-docker) for a quicker setup.

ELoRa is an [ns-3](https://www.nsnam.org) module that emulates LoRaWAN traffic in real time toward a real network server, either [ChirpStack](https://www.chirpstack.io/) or [The Things Stack](https://www.thethingsindustries.com/docs/). Simulated devices and gateways share a radio channel, and gateways UDP-encapsulate the traffic and forward it outside the simulation, so the server sees what looks like a real network. All Class A MAC primitives of the EU868 region are supported, so **the radio parameters of simulated devices react to the real server's downlink traffic**.

This fork adds a **selective downlink jamming** model, used to study how an attacker that targets downlink frames (ACKs, MAC commands, ADR) degrades LoRaWAN performance. It accompanies the paper [*Evaluating the Impact of Selective Downlink Jamming on LoRaWAN Performance*](https://doi.org/10.1109/NCA71379.2026.00042) (IEEE NCA 2026). See [Citation](#citation).

## Features

* **Selective downlink jamming** (new in this fork): a jammer that targets downlink transmissions in the end devices' receive windows, with an example scenario to reproduce the paper's experiments. See [Jamming](#selective-downlink-jamming).
* A gateway application implementing the Semtech [UDP packet forwarder protocol](https://github.com/Lora-net/packet_forwarder/blob/master/PROTOCOL.TXT) used by real gateways.
* Helpers that register devices and gateways on the server through its REST API ([ChirpStack](https://github.com/chirpstack/chirpstack/tree/master/api/proto/api), [The Things Stack](https://www.thethingsindustries.com/docs/api/reference/http/)).
* LoRaWAN cryptography (MIC and payload encryption), so the server accepts the simulated devices' frames.
* A helper to export metrics to an OTLP HTTP endpoint.
* Many fixes and improvements over the original ns-3 [LoRaWAN module](https://github.com/signetlabdei/lorawan) it extends, including ADR and retransmission fixes.

## Prerequisites

* Linux with the `libcurl` development library (`libcurl4-gnutls-dev` on Ubuntu, `curl-dev` on Alpine).
* ns-3 at the version in [`NS3-VERSION`](NS3-VERSION) (currently **ns-3.49**).
* For the emulation examples only: a running network server reachable from the machine running ELoRa.
  * `elora-cs-example` works out of the box with the default configuration of ChirpStack v4 on `localhost:8080`, tested with the [ChirpStack Docker Compose setup](https://www.chirpstack.io/docs/getting-started/docker.html). For a distributed setup, change the server address in the example and keep a Gateway Bridge container on the same machine as ELoRa.
  * `elora-tts-example` works out of the box with the default configuration of The Things Stack 3.33 on `localhost:8885`, tested with the [Docker installation](https://www.thethingsindustries.com/docs/enterprise/docker/) (see [running it as localhost](https://www.thethingsindustries.com/docs/enterprise/docker/configuration/#running-the-things-stack-as-localhost)).
  * Generate an API key on the server and paste it into the example you run.

The jamming scenarios and the other pure-simulation examples need no network server.

## Installation

Clone ns-3, clone this repository into `contrib/elora`, and check out the matching ns-3 release:

```bash
git clone https://gitlab.com/nsnam/ns-3-dev.git && cd ns-3-dev &&
git clone https://github.com/moheed-ali/elora.git contrib/elora &&
tag=$(< contrib/elora/NS3-VERSION) && tag=${tag#release } && git checkout $tag -b $tag
```

To use a tagged release instead of the latest code, add `--branch <tag>` (for example `--branch v0.4.0`) to the second `git clone`, or download the source archive from the [Releases](https://github.com/moheed-ali/elora/releases) page and extract it to `contrib/elora`.

From the `ns-3-dev` directory, configure and build:

```bash
./ns3 configure -d debug --enable-examples --enable-tests &&
./ns3 build
```

`elora` extends the original ns-3 `lorawan` module, so the two conflict if built together. If `lorawan` is also present (in `contrib` or `src`), run `./ns3 clean` and add `--enable-modules "elora;tap-bridge;csma"` to the configure command.

Check the build with the test suites:

```bash
./test.py -s lorawan
```

## Selective downlink jamming

<!-- TODO: fill in once the jamming code is merged: class names, attributes, and the exact example name/options. -->

The jamming model adds a jammer node that listens for downlink transmissions and transmits interference during the targeted receive windows (RX1/RX2), so that selected downlink frames are lost at the end devices. This lets you measure the effect of losing ACKs and MAC commands on reliability, retransmissions, ADR convergence, and energy.

Run the jamming example:

```bash
./ns3 run "elora-jamming-example --help"
./ns3 run "elora-jamming-example"
```

## Other examples

| Example | Needs a server | What it shows |
| --- | --- | --- |
| `elora-cs-example` | ChirpStack | Full emulation against ChirpStack |
| `elora-tts-example` | The Things Stack | Full emulation against The Things Stack |
| `simple-network-example`, `complete-network-example`, `network-server-example` | No | Basic simulated LoRaWAN networks |
| `adr-example` | No | Adaptive Data Rate |
| `aloha-throughput`, `parallel-reception-example` | No | Channel and gateway capacity |
| `lorawan-energy-model-example` | No | Energy consumption |
| `frame-counter-update`, `pcap-example` | No | Frame counters and PCAP capture |

Emulation examples open TAP devices, so run them with sudo:

```bash
./ns3 run --enable-sudo "elora-cs-example"
```

List an example's options with `./ns3 run "<example> --help"`.

## Documentation

* Module description: [`doc/lorawan.rst`](doc/lorawan.rst) (not fully up to date).
* The underlying [ns-3 LoRaWAN module](https://github.com/signetlabdei/lorawan).
* [ns-3 tutorial](https://www.nsnam.org/docs/tutorial/html) and [manual](https://www.nsnam.org/docs/manual/html).
* The LoRaWAN specification, from the [LoRa Alliance](https://lora-alliance.org).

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

If you use ELoRa itself, please also cite:

> A. Aimi, S. Rovedakis, F. Guillemin and S. Secci, "ELoRa: End-to-end Emulation of Massive IoT LoRaWAN Infrastructures," *NOMS 2023 - IEEE/IFIP Network Operations and Management Symposium*, Miami, FL, USA, 2023, pp. 1-3, doi: [10.1109/NOMS56928.2023.10154373](https://doi.org/10.1109/NOMS56928.2023.10154373).

```bibtex
@inproceedings{aimi2023elora,
  author    = {Aimi, Alessandro and Rovedakis, St{\'e}phane and Guillemin, Fabrice and Secci, Stefano},
  title     = {{ELoRa}: End-to-end Emulation of Massive {IoT} {LoRaWAN} Infrastructures},
  booktitle = {NOMS 2023 - 2023 IEEE/IFIP Network Operations and Management Symposium},
  address   = {Miami, FL, USA},
  year      = {2023},
  pages     = {1--3},
  doi       = {10.1109/NOMS56928.2023.10154373}
}
```

### Other publications using ELoRa

* C. F. Hernandez, O. Iova and F. Valois, "Downlink Scheduling in LoRaWAN: ChirpStack vs The Things Stack," 2024 IEEE Latin-American Conference on Communications (LATINCOM), Medellin, Colombia, 2024, pp. 1-6, doi: [10.1109/LATINCOM62985.2024.10770676](https://doi.org/10.1109/LATINCOM62985.2024.10770676).

## Credits

ELoRa was created by Alessandro Aimi at Orange; the upstream project is [nondetalle/elora](https://github.com/nondetalle/elora). The selective downlink jamming model is by Moheed Ali Kayani. Original code copyright 2022-2023 Orange.

## License

GNU GPLv2, the same license as ns-3. See [LICENSE](LICENSE).

## Getting help

Open an [issue](https://github.com/moheed-ali/elora/issues) on this repository. For questions about ELoRa's core, see the [upstream repository](https://github.com/nondetalle/elora).
