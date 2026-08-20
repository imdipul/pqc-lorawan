/*
 * Pilot simulation: duty-cycle-correct PQC handshake completion time over LoRaWAN EU868
 *
 * Extends: Sakk, Xu, Mao & Wang (2026), "Evaluating Post-Quantum Cryptography in IoT
 * Networks: Communication, Fragmentation, and Reliability," Future Internet 18(6):316.
 * That paper computes handshake feasibility from packet count and an assumed per-packet
 * delivery probability alone. It does not model LoRaWAN's mandatory duty-cycle silence
 * periods between transmissions -- this pilot adds exactly that, using the real,
 * natively-implemented duty-cycle enforcement in the signetlabdei/lorawan ns-3 module.
 *
 * ---- Everything below was verified directly against the module's real source,
 * ---- not written from memory. Verified 18 Aug 2026 against module pinned to ns-3.48:
 *
 *  - EU868 main operating sub-bands and their duty cycles (helper/lorawan-mac-helper.cc,
 *    ApplyCommonEuConfigurations()):
 *      863.0-865.0 MHz : 0.1% duty cycle
 *      865.0-868.0 MHz : 1%   duty cycle   <-- this pilot uses this band (the default)
 *      868.0-868.6 MHz : 1%   duty cycle
 *      868.7-869.2 MHz : 0.1% duty cycle
 *      869.4-869.65 MHz: 10%  duty cycle   (special higher-duty-cycle channel, unused here)
 *      869.7-870.0 MHz : 1%   duty cycle
 *
 *  - Max MAC payload per data rate, SetMaxMacPayloadForDataRate() in the same function:
 *      DR0-DR2 (SF12-SF10): 59 bytes   -> ~51 B app payload after ~8B FHDR overhead
 *      DR5-DR7 (SF7, both BW): 230 bytes -> ~222 B app payload
 *    These independently cross-validate the 51B/222B application-payload figures
 *    reported in Sakk et al. 2026 -- good, citable methodological cross-check.
 *
 *  - EndDeviceLorawanMac::Send() (model/end-device-lorawan-mac.cc) already auto-postpones
 *    a packet that would violate the duty cycle via PostponeTransmission(delay, packet),
 *    firing the m_cannotSendBecauseDutyCycle trace. We do NOT need to reimplement
 *    duty-cycle gating ourselves -- we drive fragments through this real mechanism.
 *
 *  - "StartSending" is the exact registered trace source name (model/lora-phy.cc, line
 *    ~163) fired when a transmission actually begins -- used here to chain fragments.
 *
 *  - LorawanMacHelper::EU is the exact region enum value (helper/lorawan-mac-helper.h).
 *
 * ---- What is NOT yet verified (confirm on your machine -- these will surface as
 * ---- compiler errors, not silent wrong numbers, so they're safe to iterate on):
 *  - The exact PQC handshake byte totals below are placeholders based on published
 *    ML-KEM key/ciphertext sizes. Replace with YOUR OWN liboqs-measured values from
 *    the Phase 2 replication step before treating any output as a result.
 *  - LoRaWAN adds ~13 bytes of PHY/MAC framing on top of the app payload in addition to
 *    duty-cycle spacing; this pilot's fragment count uses the app-payload figure
 *    directly for a first pass -- tighten against RFC/regional-parameter framing
 *    overhead before final runs if you want per-byte precision.
 */

#include "ns3/core-module.h"
#include "ns3/lorawan-module.h"
#include "ns3/mobility-helper.h"

#include <iostream>

using namespace ns3;
using namespace lorawan;

NS_LOG_COMPONENT_DEFINE("PqcDutyCyclePilot");

// ---------------------------------------------------------------------------
// Fragment-chaining state (kept global + simple deliberately -- this is a
// pilot for a Letter-scale paper, not production code; verbosity here would
// cost you debugging time you don't have)
// ---------------------------------------------------------------------------
static uint32_t g_fragmentsRemaining = 0;
static uint32_t g_fragmentsTotal = 0;
static Time g_handshakeStartTime;
static Ptr<EndDeviceLorawanMac> g_mac;
static uint32_t g_fragmentPayloadBytes;

void
SendNextFragment()
{
    if (g_fragmentsRemaining == 0)
    {
        Time completion = Simulator::Now() - g_handshakeStartTime;
        std::cout << "RESULT,fragments=" << g_fragmentsTotal
                  << ",wallClockCompletionSeconds=" << completion.GetSeconds() << std::endl;
        Simulator::Stop(Seconds(0)); // done -- no need to run out the full 6h ceiling
        return;
    }

    Ptr<Packet> fragment = Create<Packet>(g_fragmentPayloadBytes);
    g_mac->Send(fragment);
    g_fragmentsRemaining--;
}

// Fires on real transmission start. Schedules the next fragment shortly after
// this one begins transmitting -- if duty cycle blocks it, EndDeviceLorawanMac::
// Send() will itself postpone it internally and this handler will simply fire
// again once that postponed transmission actually goes out. This gives the
// greedy / fastest-possible completion time, which is the pilot's headline metric.
void
OnStartSending(Ptr<const Packet> packet, uint32_t /*deviceId*/)
{
    Simulator::Schedule(MilliSeconds(1), &SendNextFragment);
}

int
main(int argc, char* argv[])
{
    std::string scheme = "ML-KEM-512";
    uint32_t sf = 12; // 7 or 12

    CommandLine cmd;
    cmd.AddValue("scheme", "ML-KEM-512 or ML-KEM-1024", scheme);
    cmd.AddValue("sf", "Spreading factor: 7 or 12", sf);
    cmd.Parse(argc, argv);

    // CORRECTED 2026-08-18: the previous placeholders (2400 / 4736) mistakenly
    // used the PRIVATE (decapsulation) key size, which never leaves the device
    // and is never transmitted. Only the public (encapsulation) key + ciphertext
    // actually go over the air. Correct FIPS 203 figures:
    //   ML-KEM-512:  800B (ek) + 768B (ct)  = 1568 bytes
    //   ML-KEM-1024: 1568B (ek) + 1568B (ct) = 3136 bytes
    // Cross-check: 3136B / 51B (SF12 app payload) = 62 fragments, matching the
    // figure Sakk et al. 2026 themselves report -- good independent confirmation.
    // STILL VERIFY against your own liboqs measurements in Phase 2 before treating
    // as final -- this correction is high-confidence, not independently re-measured.
    uint32_t totalHandshakeBytes = (scheme == "ML-KEM-512") ? 1568 : 3136;

    g_fragmentPayloadBytes = (sf == 12) ? 51 : 222; // app payload, SF12 vs SF7
    g_fragmentsTotal =
        (totalHandshakeBytes + g_fragmentPayloadBytes - 1) / g_fragmentPayloadBytes;
    g_fragmentsRemaining = g_fragmentsTotal;

    NS_LOG_UNCOND("Config: scheme=" << scheme << " SF=" << sf
                                     << " fragmentPayload=" << g_fragmentPayloadBytes
                                     << "B fragmentsNeeded=" << g_fragmentsTotal);

    // ---- Channel ----
    Ptr<LogDistancePropagationLossModel> lossModel =
        CreateObject<LogDistancePropagationLossModel>();
    lossModel->SetPathLossExponent(3.76);
    lossModel->SetReference(1, 7.7);
    Ptr<PropagationDelayModel> delayModel = CreateObject<ConstantSpeedPropagationDelayModel>();
    Ptr<LoraChannel> channel = CreateObject<LoraChannel>(lossModel, delayModel);

    // ---- Positions: close range so SNR/capture is not the bottleneck we're
    // ---- studying -- we want duty cycle to be the only effect visible here.
    MobilityHelper mobility;
    Ptr<ListPositionAllocator> allocator = CreateObject<ListPositionAllocator>();
    allocator->Add(Vector(500, 0, 0)); // end device
    allocator->Add(Vector(0, 0, 0));   // gateway
    mobility.SetPositionAllocator(allocator);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");

    LoraPhyHelper phyHelper = LoraPhyHelper();
    phyHelper.SetChannel(channel);
    LorawanMacHelper macHelper = LorawanMacHelper();
    macHelper.SetRegion(LorawanMacHelper::EU); // verified enum value
    LoraHelper helper = LoraHelper();

    // ---- End device ----
    NodeContainer endDevices;
    endDevices.Create(1);
    mobility.Install(endDevices);
    phyHelper.SetDeviceType(LoraPhyHelper::ED);
    macHelper.SetDeviceType(LorawanMacHelper::ED_A);
    helper.Install(phyHelper, macHelper, endDevices);

    // ---- Gateway ----
    NodeContainer gateways;
    gateways.Create(1);
    mobility.Install(gateways);
    phyHelper.SetDeviceType(LoraPhyHelper::GW);
    macHelper.SetDeviceType(LorawanMacHelper::GW);
    helper.Install(phyHelper, macHelper, gateways);

    // ---- Lock the data rate so this run isolates ONE spreading factor
    // ---- (skip ADR entirely -- ADR reacting mid-handshake would confound
    // ---- the exact effect this pilot is trying to isolate) ----
    Ptr<LoraNetDevice> edDevice = DynamicCast<LoraNetDevice>(endDevices.Get(0)->GetDevice(0));
    g_mac = DynamicCast<EndDeviceLorawanMac>(edDevice->GetMac());
    NS_ASSERT_MSG(g_mac, "Could not get EndDeviceLorawanMac -- check ns-3/module versions");
    uint8_t dataRateIndex = (sf == 12) ? 0 : 5; // DR0=SF12, DR5=SF7/125kHz (verified table)
    g_mac->SetDataRate(dataRateIndex);

    // ---- Drive the fragment sequence off the real transmission-start trace ----
    edDevice->GetPhy()->TraceConnectWithoutContext("StartSending", MakeCallback(&OnStartSending));

    g_handshakeStartTime = Simulator::Now();
    Simulator::Schedule(Seconds(1), &SendNextFragment);

    // Generous ceiling: SF12 + 1% duty cycle across dozens of fragments can
    // legitimately need hours of simulated wall-clock time. That number IS
    // the finding -- do not shrink this to make the run "finish faster."
    // Raised from 6h to 10h after the corrected byte sizes above still left
    // limited headroom on the worst case (ML-KEM-1024 @ SF12) -- if you ever
    // see a config silently missing from results.csv again, this ceiling is
    // the first thing to check.
    Simulator::Stop(Hours(10));

    Simulator::Run();
    Simulator::Destroy();
    return 0;
}
