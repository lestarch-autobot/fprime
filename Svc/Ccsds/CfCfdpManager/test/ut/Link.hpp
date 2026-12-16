// ======================================================================
// \title  Link.hpp
// \brief  Scratch directory, file helpers and a PDU link between two nodes
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_TEST_LINK_HPP
#define SVC_CCSDS_CFCFDPMANAGER_TEST_LINK_HPP

#include <Svc/Ccsds/CfCfdpManager/test/ut/Node.hpp>
#include <functional>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

//! A directory removed with its contents when the object is destroyed
class ScratchDir {
  public:
    ScratchDir();
    ~ScratchDir();
    //! Path of a name inside the directory
    std::string path(const std::string& name) const;
    //! Create a subdirectory and return its path
    std::string mkdir(const std::string& name) const;
    const std::string& root() const { return m_root; }

  private:
    std::string m_root;
};

//! Write a file of the given size with a content that depends on the seed
void writeFile(const std::string& path, FwSizeType size, U32 seed = 1);
//! Read a whole file; `exists` tells whether it could be opened
std::vector<U8> readFile(const std::string& path, bool& exists);
bool fileExists(const std::string& path);
//! Number of entries of a directory, not counting "." and ".."
U32 countEntries(const std::string& path);
//! Remove the files of a directory; returns the number removed
U32 removeEntries(const std::string& path);

//! Direction of a PDU on a link
enum class LinkDirection { A_TO_B, B_TO_A };

//! Carries PDUs between two nodes, one cycle at a time
class Link {
  public:
    //! Decides whether a PDU is delivered; may change it
    using Filter = std::function<bool(LinkDirection, Pdu&)>;

    Link(Node& a, Node& b) : m_a(a), m_b(b) {}

    //! Cycle both nodes, then deliver what each emitted
    void step();
    //! Step until `done` returns true; returns false when maxSteps pass first
    bool run(U32 maxSteps, const std::function<bool()>& done);

    Filter filter;
    //! Every PDU emitted, delivered or not, in order
    std::vector<Pdu> fromA;
    std::vector<Pdu> fromB;

  private:
    void deliver(Node& from, Node& to, LinkDirection direction, std::vector<Pdu>& record);
    Node& m_a;
    Node& m_b;
    U32 m_step = 0;
};

// PDU field access for tests (CCSDS 727.0-B-5 section 5)
namespace PduField {
bool isFileData(const Pdu& pdu);
//! Directive code of a file directive PDU, 0 for File Data
U8 directive(const Pdu& pdu);
constexpr U8 EOF_PDU = 4;
constexpr U8 FIN = 5;
constexpr U8 ACK = 6;
constexpr U8 METADATA = 7;
constexpr U8 NAK = 8;
//! Octets of the header
FwSizeType headerSize(const Pdu& pdu);
//! Text for a failure message
std::string hex(const Pdu& pdu);
}  // namespace PduField

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif
