/*
 * Copyright (c) 2021 Alessandro Aimi
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Alessandro Aimi <alessandro.aimi@orange.com>
 *                         <alessandro.aimi@cnam.fr>
 *
 * Selective downlink jamming extension
 * Author: Moheed Ali Kayani
 */

#ifndef ATK_FORWARDER_H
#define ATK_FORWARDER_H

#include "ns3/application.h"
#include "ns3/event-id.h"
#include "ns3/gateway-lorawan-mac-attacker.h"
#include "ns3/gateway-lorawan-mac.h"
#include "ns3/ipv4-address.h"
#include "ns3/jitqueue.h"
#include "ns3/loragw_hal.h"
#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/socket.h"

#include <array>
#include <queue>

/* -------------------------------------------------------------------------- */
/* --- Constants adapted from the Semtech UDP packet forwarder -------------- */
/* -------------------------------------------------------------------------- */

#define CHECK_NULL(a)                                                                              \
    if (a == NULL)                                                                                 \
    {                                                                                              \
        return LGW_HAL_ERROR;                                                                      \
    }

#define DEFAULT_KEEPALIVE 5 /* default time interval for downstream keep-alive packet */
#define DEFAULT_STAT 30     /* default time interval for statistics */
#define PUSH_TIMEOUT_MS 100
#define PULL_TIMEOUT_MS 200 /* period for checking keepalive (PULL) threshold */
#define FETCH_SLEEP_MS 10   /* nb of ms waited when a fetch returns no packets */

#define PROTOCOL_VERSION 2 /* v1.3 */

#define PKT_PUSH_DATA 0
#define PKT_PUSH_ACK 1
#define PKT_PULL_DATA 2
#define PKT_PULL_RESP 3
#define PKT_PULL_ACK 4
#define PKT_TX_ACK 5

#define NB_PKT_MAX 8 /* max number of packets per fetch/send cycle */

#define MIN_LORA_PREAMB 6 /* minimum Lora preamble length for this application */
#define STD_LORA_PREAMB 8
#define MIN_FSK_PREAMB 3 /* minimum FSK preamble length for this application */
#define STD_FSK_PREAMB 5

#define STATUS_SIZE 200
#define TX_BUFF_SIZE ((540 * NB_PKT_MAX) + 30 + STATUS_SIZE)

namespace ns3
{
namespace lorawan
{

/**
 * \brief UDP-forwarder-style application driving a LoRaWAN downlink jammer.
 *
 * AtkForwarder is the selective-downlink-jamming counterpart of UdpForwarder.
 * It reuses the ns-3 port of the Semtech UDP packet forwarder, but instead of
 * relaying uplinks to a real network server and faithfully replaying the
 * server's downlinks, it:
 *
 *   1. overhears uplink frames received by the jammer's MAC (ReceiveFromLora);
 *   2. extracts the device address and, for devices whose address matches one
 *      of the configured target prefixes (attribute "TargetPrefixes"), treats
 *      the uplink as a jamming trigger (ExtractDownlinkContext);
 *   3. schedules a transmission in the victim's RX1 and RX2 windows
 *      (ScheduleDownlinks / RecvAndForwDatagram), building the frame locally
 *      and queueing it in the Just-In-Time (JIT) queue;
 *   4. the JIT loop (ThreadJit) then hands the frame to the jammer MAC, which
 *      transmits it at maximum power so it collides with the legitimate
 *      downlink at the end device.
 *
 * The downstream socket machinery of the original forwarder is retained for
 * structural parity but is inactive: the jammer fabricates its downlinks
 * locally rather than pulling them from a server.
 */
class AtkForwarder : public Application
{
  public:
    /**
     * \brief Get the type ID.
     * \return the object TypeId
     */
    static TypeId GetTypeId();

    AtkForwarder();
    ~AtkForwarder() override;

    /**
     * \brief Set the remote address and port.
     * \param ip   Remote IP address.
     * \param port Remote port.
     */
    void SetRemote(Address ip, uint16_t port);

    /**
     * \brief Set the remote address.
     * \param addr Remote address.
     */
    void SetRemote(Address addr);

    /**
     * \brief Set a human-readable name for this jammer, used in logs.
     * \param name The name (e.g. "Rogue-GW-1").
     */
    void SetGatewayName(std::string name);

    /** \brief Log a byte buffer in hex (debug helper). */
    void PrintHex(const uint8_t* data, size_t length);

    /**
     * \brief Set the MAC used to transmit/overhear on this node.
     *
     * Accepts either a GatewayLorawanMac or a GatewayLorawanMacAttacker and
     * resolves the concrete type for later use.
     *
     * \param mac The LorawanMac installed on this node.
     */
    void SetGatewayMac(Ptr<LorawanMac> mac);

    /**
     * \brief Receive a packet from the LoRaWAN MAC layer.
     * \param mac    The MAC that received the packet.
     * \param packet The received packet.
     * \return true if the packet was accepted.
     */
    bool ReceiveFromLora(Ptr<LorawanMac> mac, Ptr<const Packet> packet);

    /**
     * \brief Build and queue a jamming frame for a matched target device.
     *
     * Fabricates a Class A downlink locally (without any server) using the
     * reception parameters captured from the triggering uplink and queues it
     * in the JIT queue for transmission.
     */
    void RecvAndForwDatagram(bool m_uplinkSent,
                             const char* my_timestamp_str,
                             const char* my_rfch,
                             const char* my_freq,
                             const char* my_datr,
                             const char* my_codr,
                             const char* my_dev_addr,
                             const unsigned char* my_extracted_dev_addr);

    std::string m_targetPrefixes; //!< Comma-separated DevAddr prefixes to jam.

  protected:
    void DoDispose() override;

  private:
    void StartApplication() override;
    void StopApplication() override;

    /** \brief Reception parameters captured from a triggering uplink. */
    struct PendingDlContext
    {
        std::string timestamp;
        std::string rfch;
        std::string freq;
        std::string datr;
        std::string codr;
        std::string devAddr;
        std::array<uint8_t, 4> devBytes;
    };

    /** \brief Schedule jamming transmissions in the RX1 and RX2 windows. */
    void ScheduleDownlinks(PendingDlContext ctx);

    /**
     * \brief Decide whether an uplink should trigger jamming.
     *
     * Fills \p ctx with the reception parameters and returns true when the
     * source device address matches one of the configured target prefixes.
     */
    bool ExtractDownlinkContext(const lgw_pkt_rx_s* p, PendingDlContext& ctx);

    Address m_peerAddress;   //!< Remote peer address
    uint16_t m_peerPort;     //!< Remote peer port
    std::string m_gatewayName = "Jammer"; //!< Name used in logs
#ifdef NS3_LOG_ENABLE
    std::string m_peerAddressString; //!< Remote peer address string
#endif                               // NS3_LOG_ENABLE

    Ptr<GatewayLorawanMac> m_gatewayMac;         //!< Set when the MAC is a standard gateway MAC
    Ptr<GatewayLorawanMacAttacker> m_attackerMac; //!< Set when the MAC is the jammer MAC
    Ptr<LorawanMac> m_macBase;                   //!< Base MAC pointer (always set)

    /* -------------------------------------------------------------------------- */
    /* ---------------- Ns-3 integration of lora_pkt_fwd.c ---------------------- */

    /** \brief Emulate the forwarder's SX1301/gateway configuration parsing. */
    void Configure();
    static const struct coord_s m_center;

    void ThreadUp(); //!< Uplink loop: drains RX buffer and triggers jamming.
    /* THREAD UP auxiliary variables */
    Ptr<Socket> m_sockUp; //!< Socket Up (inactive on the jammer)
    EventId m_upEvent;    //!< Event to run the uplink loop
    EventId my_downEvent;
    uint8_t m_upTokenH; /* random token for acknowledgement matching */
    uint8_t m_upTokenL; /* random token for acknowledgement matching */
    timespec m_upSendTime;
    timespec m_upRecvTime;
    uint8_t m_remainingRecvAckAttempts;
    void ReceiveAck(Ptr<Socket> sockUp);

    void ThreadDown(); //!< Downlink loop (inactive: jammer has no server).
    Ptr<Socket> m_sockDown; //!< Socket Down (inactive on the jammer)
    EventId m_downEvent;
    uint8_t m_downTokenH; /* random token for acknowledgement matching */
    uint8_t m_downTokenL; /* random token for acknowledgement matching */
    bool m_reqAck;        /* whether PULL_DATA was acknowledged */
    timespec m_downSendTime;
    timespec m_downRecvTime;
    uint32_t m_autoquitCnt; /* count PULL_DATA sent since the latest PULL_ACK */
    void CheckPullCondition();
    void SockDownTimeout();
    void ReceiveDatagram(Ptr<Socket> sockDown);

    void ThreadJit(); //!< JIT loop: hands queued frames to the MAC to transmit.
    EventId m_jitEvent;

    void CollectStatistics(); //!< Periodic statistics collection loop.
    EventId m_statsEvent;

    /* -------------------------------------------------------------------------- */
    /* ---------- Functions re-implemented from loragw_hal.h ------------------- */

    int LgwReceive(int nb_pkt_max, lgw_pkt_rx_s rxpkt[]); //!< Concentrator lgw_receive
    std::queue<lgw_pkt_rx_s> m_rxPktBuff; //!< Emulated concentrator reception buffer

    int LgwStatus(uint8_t select, uint8_t* code);
    int LgwSend(struct lgw_pkt_tx_s pkt_data);

    /* -------------------------------------------------------------------------- */
    /* ---------- Global variables & functions from lora_pkt_fwd.c ------------- */

    /* packet filtering configuration */
    bool fwd_valid_pkt = true;  /* packets with PAYLOAD CRC OK are forwarded */
    bool fwd_error_pkt = false; /* packets with PAYLOAD CRC ERROR are NOT forwarded */
    bool fwd_nocrc_pkt = false; /* packets with NO PAYLOAD CRC are NOT forwarded */

    /* network configuration */
    uint64_t lgwm = 0;                       /* Lora gateway MAC address */
    int keepalive_time = DEFAULT_KEEPALIVE;  /* PULL_DATA interval [s], negative = disabled */

    /* statistics collection configuration */
    unsigned stat_interval = DEFAULT_STAT; /* statistics display interval [s] */

    /* gateway <-> MAC protocol variables */
    uint32_t net_mac_h; /* Most Significant Nibble, network order */
    uint32_t net_mac_l; /* Least Significant Nibble, network order */

    /* network protocol variables */
    struct timeval push_timeout_half = {0, (PUSH_TIMEOUT_MS * 500)}; /* cut in half for throughput */
    struct timeval pull_timeout = {0, (PULL_TIMEOUT_MS * 1000)};     /* non critical for throughput */

    /* Reference coordinates */
    struct coord_s reference_coord;

    /* Enable faking the GPS coordinates of the gateway */
    bool gps_fake_enable;

    /* measurements to establish statistics */
    uint32_t meas_nb_rx_rcv = 0;       /* count packets received */
    uint32_t meas_nb_rx_ok = 0;        /* count packets received with PAYLOAD CRC OK */
    uint32_t meas_nb_rx_bad = 0;       /* count packets received with PAYLOAD CRC ERROR */
    uint32_t meas_nb_rx_nocrc = 0;     /* count packets received with NO PAYLOAD CRC */
    uint32_t meas_up_pkt_fwd = 0;      /* number of radio packets forwarded to the server */
    uint32_t meas_up_network_byte = 0; /* sum of UDP bytes sent for upstream traffic */
    uint32_t meas_up_payload_byte = 0; /* sum of radio payload bytes sent for upstream traffic */
    uint32_t meas_up_dgram_sent = 0;   /* number of datagrams sent for upstream traffic */
    uint32_t meas_up_ack_rcv = 0;      /* number of datagrams acknowledged for upstream traffic */

    uint32_t meas_dw_pull_sent = 0;    /* number of PULL requests sent for downstream traffic */
    uint32_t meas_dw_ack_rcv = 0;      /* number of PULL requests acknowledged downstream */
    uint32_t meas_dw_dgram_rcv = 0;    /* count PULL response packets received */
    uint32_t meas_dw_network_byte = 0; /* sum of UDP bytes received for downstream traffic */
    uint32_t meas_dw_payload_byte = 0; /* sum of radio payload bytes for downstream traffic */
    uint32_t meas_nb_tx_ok = 0;        /* count packets emitted successfully */
    uint32_t meas_nb_tx_fail = 0;      /* count packets where TX failed for other reasons */
    uint32_t meas_nb_tx_requested = 0; /* count TX requests (downlinks) */
    uint32_t meas_nb_tx_rejected_collision_packet = 0; /* TX rejected: collision with a packet */
    uint32_t meas_nb_tx_rejected_collision_beacon = 0; /* TX rejected: collision with a beacon */
    uint32_t meas_nb_tx_rejected_too_late = 0;         /* TX rejected: too late to program */
    uint32_t meas_nb_tx_rejected_too_early = 0;        /* TX rejected: timestamp too far ahead */
    uint32_t meas_nb_beacon_queued = 0;                /* count beacons inserted in JIT queue */
    uint32_t meas_nb_beacon_sent = 0;                  /* count beacons actually sent */
    uint32_t meas_nb_beacon_rejected = 0;              /* count beacons rejected for queuing */

    bool report_ready = false;       /* true when a new report is ready for the server */
    char status_report[STATUS_SIZE]; /* status report as a JSON object */

    /* auto-quit function */
    uint32_t autoquit_threshold = 0; /* auto-quit after N non-ACKed PULL_DATA (0 = disabled) */

    /* Just-In-Time TX scheduling */
    struct jit_queue_s jit_queue;

    /* Gateway specificities */
    int8_t antenna_gain = 0;

    /* TX capabilities */
    struct lgw_tx_gain_lut_s txlut;        /* TX gain table */
    uint32_t tx_freq_min[LGW_RF_CHAIN_NB]; /* lowest frequency supported by TX chain */
    uint32_t tx_freq_max[LGW_RF_CHAIN_NB]; /* highest frequency supported by TX chain */

    static double difftimespec(struct timespec end, struct timespec beginning);

    int send_tx_ack(uint8_t token_h, uint8_t token_l, enum jit_error_e error);

    static void print_tx_status(uint8_t tx_status);

    /* -------------------------------------------------------------------------- */
    /* -------------------- GW OS & hardware emulation -------------------------- */

    /**
     * \brief Emulate the internal 32-bit concentrator counter used to timestamp
     *        receptions, which the server uses as a reference for downlink
     *        scheduling timestamps.
     */
    static uint32_t GetRawConcentratorTimestamp();

    /** \brief Emulate Unix's gettimeofday() using ns-3 simulation time. */
    static void GetTimeOfDay(timeval* tv);
};

} // namespace lorawan
} // namespace ns3

#endif /* ATK_FORWARDER_H */
