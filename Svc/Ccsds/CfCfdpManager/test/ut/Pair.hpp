// ======================================================================
// \title  Pair.hpp
// \brief  CfCfdpManager and a CfdpManager peer on one link, for the behavior tests
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_TEST_PAIR_HPP
#define SVC_CCSDS_CFCFDPMANAGER_TEST_PAIR_HPP

#include <Svc/Ccsds/CfCfdpManager/test/ut/CfdpManagerTester.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Link.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Unit.hpp>
#include <memory>
#include <string>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

constexpr EntityId UNIT_EID = 42;
constexpr EntityId PEER_EID = 100;  // default of FileInDefaultDestEntityId

//! CfCfdpManager and a CfdpManager peer on one link
struct Pair {
    ScratchDir scratch;
    NodeConfig unitConfig;
    NodeConfig peerConfig;
    std::unique_ptr<Unit> unit;
    std::unique_ptr<CfdpManagerTester> peer;
    std::unique_ptr<Link> link;

    Pair() {
        unitConfig.localEid = UNIT_EID;
        unitConfig.tmpDir = scratch.mkdir("unit_tmp");
        peerConfig.localEid = PEER_EID;
        peerConfig.tmpDir = scratch.mkdir("peer_tmp");
    }

    void start() {
        unit.reset(new Unit(unitConfig));
        peer.reset(new CfdpManagerTester(peerConfig));
        link.reset(new Link(*unit, *peer));
    }

    void steps(U32 count) {
        for (U32 i = 0; i < count; i++) {
            link->step();
        }
    }

    std::string src(const std::string& name, FwSizeType size = 3000) {
        const std::string path = scratch.path(name);
        writeFile(path, size);
        return path;
    }

    //! Have the peer send a file to the unit
    void peerSends(const std::string& from, const std::string& to, Class cfdpClass = Class::CLASS_2, U8 channel = 0) {
        ASSERT_TRUE(peer->sendFile(channel, UNIT_EID, cfdpClass, Keep::KEEP, from.c_str(), to.c_str()));
    }
};

inline bool sameContent(const std::string& a, const std::string& b) {
    bool existsA = false;
    bool existsB = false;
    const std::vector<U8> contentA = readFile(a, existsA);
    const std::vector<U8> contentB = readFile(b, existsB);
    return existsA && existsB && (contentA == contentB);
}

inline U32 count(const std::vector<Pdu>& pdus, bool fileData, U8 directive = 0) {
    U32 n = 0;
    for (const Pdu& pdu : pdus) {
        if (fileData ? PduField::isFileData(pdu)
                     : (!PduField::isFileData(pdu) && (PduField::directive(pdu) == directive))) {
            n++;
        }
    }
    return n;
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif
