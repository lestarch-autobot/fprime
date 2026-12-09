// ======================================================================
// \title  ApidChecks.hpp
// \brief  Compile-time checks that ComCfg.Apid is usable by the CCSDS stack
// ======================================================================

#ifndef SVC_CCSDS_UTILS_APIDCHECKS_HPP
#define SVC_CCSDS_UTILS_APIDCHECKS_HPP

#include "Fw/Com/ComPacket.hpp"
#include "config/ApidEnumAc.hpp"

// Included by ApidSequenceGenerator and ApidSequenceValidator so that every stack built from them
// checks a project's ComCfg.Apid. The deprecated ApidManager keeps its own copy of these checks.

namespace Svc {
namespace Ccsds {
namespace Utils {

static_assert(ComCfg::Apid::SPP_IDLE_PACKET == 0x07FF,
              "SPP_IDLE_PACKET must exist and equal 0x07FF (as specified by standard)");
static_assert(ComCfg::Apid::INVALID_UNINITIALIZED == 0x0800,
              "Invalid APID must be 0x0800 (11 bits values allow 0-2047)");
static_assert(ComCfg::Apid::FW_PACKET_COMMAND == Fw::ComPacketType::FW_PACKET_COMMAND,
              "APID FW_PACKET_COMMAND must exist, used by the Framework");
static_assert(ComCfg::Apid::FW_PACKET_TELEM == Fw::ComPacketType::FW_PACKET_TELEM,
              "APID FW_PACKET_TELEM must exist, used by the Framework");
static_assert(ComCfg::Apid::FW_PACKET_LOG == Fw::ComPacketType::FW_PACKET_LOG,
              "APID FW_PACKET_LOG must exist, used by the Framework");
static_assert(ComCfg::Apid::FW_PACKET_FILE == Fw::ComPacketType::FW_PACKET_FILE,
              "APID FW_PACKET_FILE must exist, used by the Framework");
static_assert(ComCfg::Apid::FW_PACKET_PACKETIZED_TLM == Fw::ComPacketType::FW_PACKET_PACKETIZED_TLM,
              "APID FW_PACKET_PACKETIZED_TLM must exist, used by the Framework");
static_assert(ComCfg::Apid::FW_PACKET_UNKNOWN == Fw::ComPacketType::FW_PACKET_UNKNOWN,
              "APID FW_PACKET_UNKNOWN must exist, used by the Framework");

}  // namespace Utils
}  // namespace Ccsds
}  // namespace Svc

#endif
