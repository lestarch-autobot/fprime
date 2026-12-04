// ======================================================================
// \title  DpCatalogRulesTester.cpp
// \brief  Black-box, rules-based tests for DpCatalog
//
// The component is driven only through its commands and ports, and
// observed only through its events, command responses, port calls and the
// file system. Expected behavior comes from a shadow model: the data
// product files on disk, the records of the state file, the catalog, and
// the transmission under way.
//
// Events with a throttle are not checked by the random rules: the
// component never clears those throttles, so they fall silent.
// ======================================================================

#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "DpCatalogGTestBase.hpp"
#include "Fw/Dp/DpContainer.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Fw/Types/MemAllocator.hpp"
#include "Fw/Types/String.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/DpCatalog/DpCatalog.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "config/DpCfg.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;
constexpr FwEnumStoreType RULES_MEM_ID = 100;

constexpr U32 NUM_PRODUCTS = 12;   //!< Data products that may exist
constexpr U32 NUM_PRIORITIES = 5;  //!< Priorities in use: 0 to this value

// The opcodes of the commands
constexpr FwOpcodeType OP_BUILD = 0;
constexpr FwOpcodeType OP_START = 1;
constexpr FwOpcodeType OP_STOP = 2;
constexpr FwOpcodeType OP_CLEAR = 3;
constexpr FwOpcodeType OP_START_PRIORITY = 4;
constexpr FwOpcodeType OP_SET_PRIORITY = 5;
constexpr FwOpcodeType OP_DELETE = 6;
constexpr FwOpcodeType OP_RETRANSMIT = 7;

//! An allocator that gives room for a fixed number of records, whatever the request
class LimitedAllocator : public Fw::MemAllocator {
  public:
    explicit LimitedAllocator(FwSizeType slots) : m_slots(slots) {}
    void* allocate(const FwEnumStoreType identifier,
                   FwSizeType& size,
                   bool& recoverable,
                   FwSizeType alignment) override {
        // The component asks for DP_MAX_FILES records
        void* const memory = (this->m_slots > 0) ? ::malloc(size) : nullptr;
        size = (size / DP_MAX_FILES) * this->m_slots;
        recoverable = false;
        return memory;
    }
    void deallocate(const FwEnumStoreType identifier, void* ptr) override { ::free(ptr); }

  private:
    FwSizeType m_slots;  //!< The number of records
};

}  // namespace

class DpCatalogRulesTester : public DpCatalogGTestBase {
  public:
    DpCatalogRulesTester() : DpCatalogGTestBase("Tester", RULES_MAX_HISTORY), component("DpCatalog") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_CmdDisp(0, this->component.get_CmdDisp_InputPort(0));
        this->connect_to_addToCat(0, this->component.get_addToCat_InputPort(0));
        this->connect_to_fileDone(0, this->component.get_fileDone_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->component.set_CmdReg_OutputPort(0, this->get_from_CmdReg(0));
        this->component.set_CmdStatus_OutputPort(0, this->get_from_CmdStatus(0));
        this->component.set_Log_OutputPort(0, this->get_from_Log(0));
        this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));
        this->component.set_Time_OutputPort(0, this->get_from_Time(0));
        this->component.set_Tlm_OutputPort(0, this->get_from_Tlm(0));
        this->component.set_fileOut_OutputPort(0, this->get_from_fileOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));

        // Two directories of data products and a state file, in a directory of this process
        char root[] = "/tmp/dpcat_rules_XXXXXX";
        EXPECT_NE(nullptr, mkdtemp(root));
        this->m_root = root;
        for (U32 dir = 0; dir < 2; dir++) {
            this->m_dirs[dir] = this->m_root + "/dir" + std::to_string(dir);
            EXPECT_EQ(0, mkdir(this->m_dirs[dir].c_str(), 0777));
        }
        this->m_stateFile = this->m_root + "/state.dat";

        // The products that may exist: each one has its own id and time, and its own directory
        for (U32 i = 0; i < NUM_PRODUCTS; i++) {
            Product& product = this->m_products[i];
            product.dir = i % 2;
            product.id = 100 + (i / 3);
            product.sec = 1000 + (i % 4);
            product.usec = i * 10;
            Fw::String name;
            name.format(DP_FILENAME_FORMAT, this->m_dirs[product.dir].c_str(), product.id, product.sec, product.usec);
            product.name = name.toChar();
        }
    }

    ~DpCatalogRulesTester() {
        this->component.shutdown();
        this->component.deinit();
        const std::string command = "rm -rf " + this->m_root;
        (void)system(command.c_str());
    }

    //! Configure the component with the two directories and the state file
    void configure(Fw::MemAllocator& allocator) {
        Fw::FileNameString dirs[2] = {Fw::FileNameString(this->m_dirs[0].c_str()),
                                      Fw::FileNameString(this->m_dirs[1].c_str())};
        Fw::FileNameString stateFile(this->m_stateFile.c_str());
        this->component.configure(Fw::ExternalArray<Fw::FileNameString>(dirs, 2), stateFile, RULES_MEM_ID, allocator);
    }

    // ----------------------------------------------------------------------
    // Rules (group: Catalog)
    // ----------------------------------------------------------------------

    //! Write the file of a data product that has none, and sometimes tell the component
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, WriteProduct);

    //! Tell the component of a data product file that exists
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, AddToCatalog);

    //! Build the catalog
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, Build);

    //! Start the transmission: waiting or not, for all priorities or a range, valid or not
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, StartXmit);

    //! Report the end of a file transmission: good, failed, or one that is not under way
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, FileDone);

    //! Stop the transmission
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, StopXmit);

    //! Clear the catalog
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, Clear);

    //! Set the priority of a data product
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, SetPriority);

    //! Delete a data product
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, Delete);

    //! Ask for a data product to be transmitted again
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, Retransmit);

    //! Make the next request to send a file fail
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, RefuseNextSend);

    //! Ping the component
    FW_RBT_DEFINE_RULE(DpCatalogRulesTester, Catalog, Ping);

  public:
    //! Apply the Catalog rules in a random order
    void runRandomScenario(U32 steps) {
        Catalog__WriteProduct writeProduct;
        Catalog__AddToCatalog addToCatalog;
        Catalog__Build build;
        Catalog__StartXmit startXmit;
        Catalog__FileDone fileDone;
        Catalog__StopXmit stopXmit;
        Catalog__Clear clear;
        Catalog__SetPriority setPriority;
        Catalog__Delete deleteProduct;
        Catalog__Retransmit retransmit;
        Catalog__RefuseNextSend refuseNextSend;
        Catalog__Ping ping;
        STest::Rule<DpCatalogRulesTester>* rules[] = {
            &writeProduct, &writeProduct,  &writeProduct, &addToCatalog, &build,          &build,
            &startXmit,    &startXmit,     &startXmit,    &fileDone,     &fileDone,       &fileDone,
            &fileDone,     &fileDone,      &fileDone,     &stopXmit,     &clear,          &setPriority,
            &setPriority,  &deleteProduct, &retransmit,   &retransmit,   &refuseNextSend, &ping};
        STest::RandomScenario<DpCatalogRulesTester> random("Random Catalog rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<DpCatalogRulesTester> bounded("Bounded random Catalog rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

    // ----------------------------------------------------------------------
    // Helpers, public for the tests of a single path
    // ----------------------------------------------------------------------

    //! Run the component task once
    void dispatch() { ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component)); }

    //! Write the file of a data product. The name is that of the product, unless another is given.
    void writeFile(U32 index,
                   U32 priority,
                   U32 dataSize,
                   bool transmitted,
                   bool corrupt,
                   const std::string& otherName = "",
                   U32 extraBytes = 0) {
        Product& product = this->m_products[index];
        const FwSizeType packetSize = Fw::DpContainer::getPacketSizeForDataSize(dataSize);
        std::vector<U8> packet(packetSize + extraBytes);
        Fw::Buffer buffer(packet.data(), static_cast<Fw::Buffer::SizeType>(packetSize));
        Fw::DpContainer container(product.id, buffer);
        container.setPriority(priority);
        container.setTimeTag(Fw::Time(product.sec, product.usec));
        container.setDpState(transmitted ? Fw::DpState::TRANSMITTED : Fw::DpState::UNTRANSMITTED);
        container.setDataSize(dataSize);
        for (U32 i = 0; i < dataSize; i++) {
            packet[Fw::DpContainer::DATA_OFFSET + i] = static_cast<U8>(i);
        }
        container.serializeHeader();
        container.updateDataHash();
        if (corrupt) {
            packet[Fw::DpContainer::HEADER_HASH_OFFSET]++;
        }
        std::ofstream stream(otherName.empty() ? product.name : otherName, std::ios::binary | std::ios::trunc);
        stream.write(reinterpret_cast<const char*>(packet.data()), static_cast<std::streamsize>(packet.size()));
        ASSERT_TRUE(stream.good());
        if (otherName.empty()) {
            product.onDisk = true;
            product.filePriority = priority;
            product.fileTransmitted = transmitted;
            product.corrupt = corrupt;
            product.size = static_cast<U32>(packet.size());
        }
    }

    //! Send a command, run it, and check its only response
    void checkBuild(Fw::CmdResponse response) {
        this->clearHistory();
        this->sendCmd_BUILD_CATALOG(RULES_INSTANCE, 1);
        this->dispatch();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, OP_BUILD, 1, response);
    }

    //! Start the transmission of all priorities without waiting, and check the response
    void checkStart(Fw::CmdResponse response) {
        this->clearHistory();
        this->sendCmd_START_XMIT_CATALOG(RULES_INSTANCE, 2, Fw::Wait::NO_WAIT, false);
        this->dispatch();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, OP_START, 2, response);
    }

    //! Report the good end of the file transmission under way
    void finishFile() {
        this->invoke_to_fileDone(0, Svc::SendFileResponse(Svc::SendFileStatus::STATUS_OK, this->m_lastContext));
        this->dispatch();
    }

    //! Configure the component with the older form of the call: a plain array of directories
    void configureWithPlainArray(Fw::MemAllocator& allocator) {
        Fw::FileNameString dirs[DP_MAX_DIRECTORIES];
        dirs[0] = this->m_dirs[0].c_str();
        dirs[1] = this->m_dirs[1].c_str();
        Fw::FileNameString stateFile(this->m_stateFile.c_str());
        // The call is deprecated, and is still part of the component
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
        this->component.configure(dirs, 2, stateFile, RULES_MEM_ID, allocator);
#pragma GCC diagnostic pop
    }

    //! Configure the component with one directory, and the state file
    void configureWithDirectory(const std::string& directory, Fw::MemAllocator& allocator) {
        Fw::FileNameString dirs[1] = {Fw::FileNameString(directory.c_str())};
        Fw::FileNameString stateFile(this->m_stateFile.c_str());
        this->component.configure(Fw::ExternalArray<Fw::FileNameString>(dirs, 1), stateFile, RULES_MEM_ID, allocator);
    }

    //! Tell the component of a file, by name
    void addFile(const std::string& name) {
        this->clearHistory();
        this->invoke_to_addToCat(0, Fw::String(name.c_str()), 0, 0);
        this->dispatch();
    }

    //! Set the priority of a product, and check the response
    void checkSetPriority(U32 index, U32 priority, Fw::CmdResponse response) {
        const Product& product = this->m_products[index];
        this->clearHistory();
        this->sendCmd_SET_DP_PRIORITY(RULES_INSTANCE, 3, product.id, product.sec, product.usec, priority);
        this->dispatch();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, OP_SET_PRIORITY, 3, response);
    }

    // Check the number of events of one kind since the last command or port call
    void assertNoMemory(U32 size) { ASSERT_EVENTS_ComponentNoMemory_SIZE(size); }
    void assertAdded(U32 size) { ASSERT_EVENTS_DpFileAdded_SIZE(size); }
    void assertSkipped(U32 size) { ASSERT_EVENTS_DpFileSkipped_SIZE(size); }
    void assertCompleted(U32 size) { ASSERT_EVENTS_ProductComplete_SIZE(size); }
    void assertCatalogFull(U32 size) { ASSERT_EVENTS_CatalogFull_SIZE(size); }
    void assertDpCatalogFull(U32 size) { ASSERT_EVENTS_DpCatalogFull_SIZE(size); }
    void assertStateFileOpenError(U32 size) { ASSERT_EVENTS_StateFileOpenError_SIZE(size); }
    void assertStateFileReadError(U32 size) { ASSERT_EVENTS_StateFileReadError_SIZE(size); }
    void assertStateFileWriteError(U32 size) { ASSERT_EVENTS_StateFileWriteError_SIZE(size); }
    void assertDirectoryOpenError(U32 size) { ASSERT_EVENTS_DirectoryOpenError_SIZE(size); }
    void assertFileNameFormatError(U32 size) { ASSERT_EVENTS_FileNameFormatError_SIZE(size); }
    void assertDirectoryNotManaged(U32 size) { ASSERT_EVENTS_DirectoryNotManaged_SIZE(size); }
    void assertFileSizeError(U32 size) { ASSERT_EVENTS_FileSizeError_SIZE(size); }
    void assertFileOpenError(U32 size) { ASSERT_EVENTS_FileOpenError_SIZE(size); }
    void assertFileCorruptedDataError(U32 size) { ASSERT_EVENTS_FileCorruptedDataError_SIZE(size); }
    void assertFileReadError(U32 size) { ASSERT_EVENTS_FileReadError_SIZE(size); }
    void assertFileHdrDesError(U32 size) { ASSERT_EVENTS_FileHdrDesError_SIZE(size); }

    const std::string& root() const { return this->m_root; }
    const std::string& dir(U32 index) const { return this->m_dirs[index]; }
    const std::string& stateFile() const { return this->m_stateFile; }
    const std::string& productName(U32 index) const { return this->m_products[index].name; }

  private:
    //! A data product, in the model
    struct Product {
        // What it is
        U32 dir;           //!< The directory of its file
        FwDpIdType id;     //!< Its id
        U32 sec;           //!< The seconds of its time
        U32 usec;          //!< The microseconds of its time
        std::string name;  //!< The name of its file
        // Its file
        bool onDisk = false;           //!< Whether the file exists
        U32 filePriority = 0;          //!< The priority in the file
        bool fileTransmitted = false;  //!< Whether the file says that it was transmitted
        bool corrupt = false;          //!< Whether the checksum of the header is wrong
        U32 size = 0;                  //!< The size of the file
        // Its record in the state file
        bool recorded = false;           //!< Whether there is a record
        U32 recordPriority = 0;          //!< The priority in the record
        bool recordTransmitted = false;  //!< Whether the record says that it was transmitted
        // Its entry in the catalog
        bool inCatalog = false;  //!< Whether it is in the catalog
        U32 priority = 0;        //!< The priority in the catalog
    };

    //! A command response that the component owes
    struct Response {
        FwOpcodeType opcode;
        U32 seq;
        Fw::CmdResponse response;
    };

    //! Handle a request to send a file: accept it with a new context, or refuse it
    Svc::SendFileResponse from_fileOut_handler(FwIndexType portNum,
                                               const Fw::StringBase& sourceFileName,
                                               const Fw::StringBase& destFileName,
                                               U32 offset,
                                               U32 length) override {
        this->pushFromPortEntry_fileOut(sourceFileName, destFileName, offset, length);
        if (this->m_refuseNextSend) {
            this->m_refuseNextSend = false;
            return Svc::SendFileResponse(Svc::SendFileStatus::STATUS_BUSY, 0);
        }
        this->m_lastContext++;
        return Svc::SendFileResponse(Svc::SendFileStatus::STATUS_OK, this->m_lastContext);
    }

    // ----------------------------------------------------------------------
    // The model
    // ----------------------------------------------------------------------

    //! Forget what the component sent, and what the model expects it to send
    void begin() {
        this->clearHistory();
        this->m_expectAdded = 0;
        this->m_expectSkipped = 0;
        this->m_expectSends = 0;
        this->m_expectCompleted = 0;
        this->m_expectXmitDone = 0;
        this->m_expectResponses.clear();
        this->m_refusedBefore = this->m_refuseNextSend;
    }

    //! Check what the component sent against what the model expects
    void check() {
        ASSERT_EVENTS_DpFileAdded_SIZE(this->m_expectAdded);
        ASSERT_EVENTS_DpFileSkipped_SIZE(this->m_expectSkipped);
        ASSERT_EVENTS_SendingProduct_SIZE(this->m_expectSends);
        ASSERT_from_fileOut_SIZE(this->m_expectSends);
        ASSERT_EVENTS_ProductComplete_SIZE(this->m_expectCompleted);
        ASSERT_EVENTS_CatalogXmitCompleted_SIZE(this->m_expectXmitDone);
        ASSERT_EQ(this->m_modelContext, this->m_lastContext);
        ASSERT_CMD_RESPONSE_SIZE(this->m_expectResponses.size());
        for (U32 i = 0; i < this->m_expectResponses.size(); i++) {
            const Response& response = this->m_expectResponses[i];
            ASSERT_CMD_RESPONSE(i, response.opcode, response.seq, response.response);
        }
    }

    void expectResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
        const Response expected = {opcode, seq, response};
        this->m_expectResponses.push_back(expected);
    }

    //! The component answers the command that waits for the transmission, if any
    void answerWaiting(Fw::CmdResponse response) {
        if (this->m_waiting) {
            this->expectResponse(this->m_waitOpcode, this->m_waitSeq, response);
            this->m_waiting = false;
        }
    }

    //! The transmission is abandoned
    void abortXmit() {
        this->m_hasCurrent = false;
        this->m_xmit = false;
        this->answerWaiting(Fw::CmdResponse::EXECUTION_ERROR);
    }

    //! Whether a product goes before another in the catalog
    bool goesBefore(const Product& a, const Product& b) const {
        if (a.priority != b.priority) {
            return a.priority < b.priority;
        }
        if (a.sec != b.sec) {
            return a.sec < b.sec;
        }
        if (a.usec != b.usec) {
            return a.usec < b.usec;
        }
        if (a.id != b.id) {
            return a.id < b.id;
        }
        return a.dir < b.dir;
    }

    //! The component takes the next product of the catalog, and asks for its file to be sent
    void sendNext() {
        if ((!this->m_xmit) || this->m_hasCurrent) {
            return;
        }
        U32 next = NUM_PRODUCTS;
        for (U32 i = 0; i < NUM_PRODUCTS; i++) {
            const Product& product = this->m_products[i];
            if (product.inCatalog && (product.priority >= this->m_startPriority) &&
                (product.priority <= this->m_endPriority) &&
                ((next == NUM_PRODUCTS) || this->goesBefore(product, this->m_products[next]))) {
                next = i;
            }
        }
        if (next == NUM_PRODUCTS) {
            this->m_xmit = false;
            this->m_expectXmitDone++;
            this->answerWaiting(Fw::CmdResponse::OK);
            return;
        }
        this->m_current = next;
        this->m_hasCurrent = true;
        this->m_expectSends++;
        if (this->m_refusedBefore) {
            // The tester refuses the request
            this->m_refusedBefore = false;
            this->abortXmit();
        } else {
            this->m_currentContext = ++this->m_modelContext;
        }
    }

    //! The component reads the file of a product, to put it in the catalog
    //! \return Whether the product was put in the catalog
    bool processFile(U32 index, bool useRecord = true) {
        Product& product = this->m_products[index];
        if (product.corrupt) {
            return false;
        }
        const bool recorded = useRecord && this->m_built && product.recorded;
        const bool transmitted = recorded ? product.recordTransmitted : product.fileTransmitted;
        if (transmitted) {
            this->m_expectSkipped++;
            return false;
        }
        if (product.inCatalog) {
            return false;
        }
        product.inCatalog = true;
        product.priority = recorded ? product.recordPriority : product.filePriority;
        this->m_pendingFiles++;
        this->m_pendingBytes += product.size;
        this->m_expectAdded++;
        return true;
    }

    //! The transmission starts again, if it is to remain active and there is a product to send
    void resumeIfRemainActive() {
        if ((!this->m_xmit) && this->m_remainActive) {
            for (U32 i = 0; i < NUM_PRODUCTS; i++) {
                const Product& product = this->m_products[i];
                if (product.inCatalog && (product.priority >= this->m_startPriority) &&
                    (product.priority <= this->m_endPriority)) {
                    this->m_xmit = true;
                    this->sendNext();
                    return;
                }
            }
        }
    }

    //! Tell the component of the file of a product, and check what it does
    void addToCatalog(U32 index) {
        this->begin();
        const Product& product = this->m_products[index];
        this->invoke_to_addToCat(0, Fw::String(product.name.c_str()), 0, 0);
        this->dispatch();
        if (!this->m_built) {
            ASSERT_EVENTS_NotLoaded_SIZE(1);
            ASSERT_EVENTS_NotLoaded(0, product.name.c_str());
        } else {
            ASSERT_EVENTS_ProcessingFile_SIZE(1);
            if (this->processFile(index)) {
                ASSERT_EVENTS_DpFileAdded(0, product.name.c_str());
                this->resumeIfRemainActive();
            }
        }
        this->check();
    }

    //! Pick a product: one with a file if there is one
    U32 pickProduct(bool onDisk) const {
        U32 candidates[NUM_PRODUCTS];
        U32 count = 0;
        for (U32 i = 0; i < NUM_PRODUCTS; i++) {
            if (this->m_products[i].onDisk == onDisk) {
                candidates[count++] = i;
            }
        }
        return (count == 0) ? STest::Pick::lowerUpper(0, NUM_PRODUCTS - 1)
                            : candidates[STest::Pick::lowerUpper(0, count - 1)];
    }

    bool hasProduct(bool onDisk) const {
        for (U32 i = 0; i < NUM_PRODUCTS; i++) {
            if (this->m_products[i].onDisk == onDisk) {
                return true;
            }
        }
        return false;
    }

  private:
    DpCatalog component;  //!< Component under test

    std::string m_root;             //!< The directory of this test
    std::string m_dirs[2];          //!< The directories of the data products
    std::string m_stateFile;        //!< The state file
    U32 m_lastContext = 0;          //!< The context of the last request to send a file that was accepted
    bool m_refuseNextSend = false;  //!< Whether the next request to send a file is refused

    // Model
    Product m_products[NUM_PRODUCTS];  //!< The data products
    bool m_built = false;              //!< Whether the catalog is built
    bool m_xmit = false;               //!< Whether the transmission is in progress
    bool m_hasCurrent = false;         //!< Whether a file is being sent
    U32 m_current = 0;                 //!< The product whose file is being sent
    U32 m_modelContext = 0;            //!< The context of the last request that the tester accepted
    U32 m_currentContext = 0;          //!< The context of the file being sent
    bool m_waiting = false;            //!< Whether a command waits for the transmission
    FwOpcodeType m_waitOpcode = 0;     //!< The opcode of the command that waits
    U32 m_waitSeq = 0;                 //!< The sequence number of the command that waits
    bool m_remainActive = false;       //!< Whether the transmission starts again when a product is added
    U32 m_startPriority = 0;           //!< The first priority to transmit
    U32 m_endPriority = std::numeric_limits<FwDpPriorityType>::max();  //!< The last priority to transmit
    U32 m_pendingFiles = 0;                                            //!< Products in the catalog
    U64 m_pendingBytes = 0;                                            //!< Bytes in the catalog
    U32 m_seq = 0;                                                     //!< The sequence number of the last command

    // What the model expects the component to send in a step
    U32 m_expectAdded = 0;                    //!< DpFileAdded events
    U32 m_expectSkipped = 0;                  //!< DpFileSkipped events
    U32 m_expectSends = 0;                    //!< Requests to send a file, each with a SendingProduct event
    U32 m_expectCompleted = 0;                //!< ProductComplete events
    U32 m_expectXmitDone = 0;                 //!< CatalogXmitCompleted events
    bool m_refusedBefore = false;             //!< Whether the first request of the step is refused
    std::vector<Response> m_expectResponses;  //!< Command responses
};

// ----------------------------------------------------------------------
// Files
// ----------------------------------------------------------------------

bool DpCatalogRulesTester::Catalog__WriteProduct__precondition() const {
    return this->hasProduct(false);
}

void DpCatalogRulesTester::Catalog__WriteProduct__action() {
    const U32 index = this->pickProduct(false);
    const U32 choice = STest::Pick::lowerUpper(0, 9);
    this->writeFile(index, STest::Pick::lowerUpper(0, NUM_PRIORITIES), STest::Pick::lowerUpper(0, 200), choice == 0,
                    choice == 1);
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        this->addToCatalog(index);
    }
}

bool DpCatalogRulesTester::Catalog__AddToCatalog__precondition() const {
    return this->hasProduct(true);
}

void DpCatalogRulesTester::Catalog__AddToCatalog__action() {
    this->addToCatalog(this->pickProduct(true));
}

// ----------------------------------------------------------------------
// Catalog
// ----------------------------------------------------------------------

bool DpCatalogRulesTester::Catalog__Build__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__Build__action() {
    this->begin();
    const U32 seq = ++this->m_seq;
    this->sendCmd_BUILD_CATALOG(RULES_INSTANCE, seq);
    this->dispatch();
    if (this->m_xmit) {
        this->expectResponse(OP_BUILD, seq, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_CatalogBuildComplete_SIZE(0);
        this->check();
        return;
    }
    // The catalog is made again from the files and the records of the state file
    this->m_built = true;
    this->m_hasCurrent = false;
    this->m_pendingFiles = 0;
    this->m_pendingBytes = 0;
    for (U32 i = 0; i < NUM_PRODUCTS; i++) {
        this->m_products[i].inCatalog = false;
    }
    ASSERT_EVENTS_ProcessingDirectory_SIZE(2);
    ASSERT_EVENTS_ProcessingDirectoryComplete_SIZE(2);
    U32 total = 0;
    U32 files = 0;
    for (U32 dir = 0; dir < 2; dir++) {
        for (U32 i = 0; i < NUM_PRODUCTS; i++) {
            if (this->m_products[i].onDisk && (this->m_products[i].dir == dir)) {
                files++;
                total += this->processFile(i) ? 1 : 0;
            }
        }
        ASSERT_EVENTS_ProcessingDirectoryComplete(dir, this->m_dirs[dir].c_str(), total, this->m_pendingFiles,
                                                  this->m_pendingBytes);
    }
    ASSERT_EVENTS_ProcessingFile_SIZE(files);
    ASSERT_EVENTS_CatalogBuildComplete_SIZE(1);
    this->expectResponse(OP_BUILD, seq, Fw::CmdResponse::OK);
    this->check();
}

bool DpCatalogRulesTester::Catalog__Clear__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__Clear__action() {
    this->begin();
    const U32 seq = ++this->m_seq;
    this->sendCmd_CLEAR_CATALOG(RULES_INSTANCE, seq);
    this->dispatch();
    if (this->m_xmit) {
        this->abortXmit();
    }
    ASSERT_EVENTS_CatalogCleared_SIZE(1);
    ASSERT_EVENTS_CatalogCleared(0, this->m_pendingFiles, this->m_pendingBytes);
    this->m_built = false;
    this->m_hasCurrent = false;
    this->m_pendingFiles = 0;
    this->m_pendingBytes = 0;
    for (U32 i = 0; i < NUM_PRODUCTS; i++) {
        this->m_products[i].inCatalog = false;
    }
    this->expectResponse(OP_CLEAR, seq, Fw::CmdResponse::OK);
    this->check();
}

// ----------------------------------------------------------------------
// Transmission
// ----------------------------------------------------------------------

bool DpCatalogRulesTester::Catalog__StartXmit__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__StartXmit__action() {
    this->begin();
    const U32 seq = ++this->m_seq;
    const bool wait = STest::Pick::lowerUpper(0, 1) == 0;
    const bool remainActive = STest::Pick::lowerUpper(0, 1) == 0;
    const bool range = STest::Pick::lowerUpper(0, 1) == 0;
    U32 startPriority = 0;
    U32 endPriority = std::numeric_limits<FwDpPriorityType>::max();
    FwOpcodeType opcode = OP_START;
    if (range) {
        // One time in ten or so, the range is not valid
        opcode = OP_START_PRIORITY;
        startPriority = STest::Pick::lowerUpper(0, NUM_PRIORITIES);
        endPriority = STest::Pick::lowerUpper((startPriority > 1) ? (startPriority - 1) : 0, NUM_PRIORITIES);
        this->sendCmd_START_XMIT_CATALOG_WITH_PRIORITY(RULES_INSTANCE, seq, wait ? Fw::Wait::WAIT : Fw::Wait::NO_WAIT,
                                                       remainActive, startPriority, endPriority);
    } else {
        this->sendCmd_START_XMIT_CATALOG(RULES_INSTANCE, seq, wait ? Fw::Wait::WAIT : Fw::Wait::NO_WAIT, remainActive);
    }
    this->dispatch();
    if (startPriority > endPriority) {
        ASSERT_EVENTS_XmitPriorityRangeInvalid_SIZE(1);
        ASSERT_EVENTS_XmitPriorityRangeInvalid(0, startPriority, endPriority);
        this->expectResponse(opcode, seq, Fw::CmdResponse::VALIDATION_ERROR);
        this->check();
        return;
    }
    this->m_remainActive = remainActive;
    if (this->m_xmit || (!this->m_built)) {
        // The component forgets the earlier command that waits for the transmission, if any:
        // that command never gets its response
        ASSERT_EVENTS_XmitUnbuiltCatalog_SIZE(this->m_xmit ? 0 : 1);
        ASSERT_EVENTS_CatalogXmitRangeStarted_SIZE(0);
        this->m_waiting = false;
        this->expectResponse(opcode, seq, Fw::CmdResponse::EXECUTION_ERROR);
        this->check();
        return;
    }
    if (wait) {
        this->m_waiting = true;
        this->m_waitOpcode = opcode;
        this->m_waitSeq = seq;
    }
    this->m_startPriority = startPriority;
    this->m_endPriority = endPriority;
    ASSERT_EVENTS_CatalogXmitRangeStarted_SIZE(1);
    ASSERT_EVENTS_CatalogXmitRangeStarted(0, startPriority, endPriority);
    this->m_xmit = true;
    this->sendNext();
    if (!wait) {
        this->expectResponse(opcode, seq, Fw::CmdResponse::OK);
    }
    this->check();
    if (this->m_hasCurrent && (this->m_expectSends == 1)) {
        const Product& product = this->m_products[this->m_current];
        ASSERT_EVENTS_SendingProduct(0, product.name.c_str(), product.size, product.priority);
        const Fw::String name(product.name.c_str());
        ASSERT_from_fileOut(0, name, name, 0, 0);
    }
}

bool DpCatalogRulesTester::Catalog__FileDone__precondition() const {
    return this->m_lastContext > 0;
}

void DpCatalogRulesTester::Catalog__FileDone__action() {
    this->begin();
    const U32 choice = STest::Pick::lowerUpper(0, 9);
    const U32 context = (choice == 0) ? (this->m_lastContext + 1000) : this->m_lastContext;
    const bool good = choice != 1;
    this->invoke_to_fileDone(
        0, Svc::SendFileResponse(good ? Svc::SendFileStatus::STATUS_OK : Svc::SendFileStatus::STATUS_ERROR, context));
    this->dispatch();
    if ((!this->m_hasCurrent) || (context != this->m_currentContext)) {
        // Not the file being sent: nothing changes
    } else if (!good) {
        this->abortXmit();
    } else {
        // The product is transmitted: it leaves the catalog, and its record says so
        Product& product = this->m_products[this->m_current];
        this->m_pendingFiles--;
        this->m_pendingBytes -= product.size;
        this->m_expectCompleted++;
        ASSERT_EVENTS_ProductComplete_SIZE(1);
        ASSERT_EVENTS_ProductComplete(0, product.name.c_str(), this->m_pendingFiles, this->m_pendingBytes);
        product.recorded = true;
        product.recordPriority = product.priority;
        product.recordTransmitted = true;
        product.inCatalog = false;
        this->m_hasCurrent = false;
        this->sendNext();
    }
    this->check();
}

bool DpCatalogRulesTester::Catalog__StopXmit__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__StopXmit__action() {
    this->begin();
    const U32 seq = ++this->m_seq;
    this->sendCmd_STOP_XMIT_CATALOG(RULES_INSTANCE, seq);
    this->dispatch();
    ASSERT_EVENTS_XmitNotActive_SIZE(this->m_xmit ? 0 : 1);
    ASSERT_EVENTS_CatalogXmitStopped_SIZE(this->m_xmit ? 1 : 0);
    if (this->m_xmit) {
        // The file being sent, if any, is still expected to end
        this->m_xmit = false;
        this->answerWaiting(Fw::CmdResponse::OK);
    }
    this->expectResponse(OP_STOP, seq, Fw::CmdResponse::OK);
    this->check();
}

bool DpCatalogRulesTester::Catalog__RefuseNextSend__precondition() const {
    return !this->m_refuseNextSend;
}

void DpCatalogRulesTester::Catalog__RefuseNextSend__action() {
    this->m_refuseNextSend = true;
}

// ----------------------------------------------------------------------
// Commands on a data product
// ----------------------------------------------------------------------

bool DpCatalogRulesTester::Catalog__SetPriority__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__SetPriority__action() {
    this->begin();
    const U32 seq = ++this->m_seq;
    const U32 index = this->pickProduct(STest::Pick::lowerUpper(0, 9) != 0);
    Product& product = this->m_products[index];
    const U32 priority = STest::Pick::lowerUpper(0, NUM_PRIORITIES);
    this->sendCmd_SET_DP_PRIORITY(RULES_INSTANCE, seq, product.id, product.sec, product.usec, priority);
    this->dispatch();
    if (!product.inCatalog) {
        ASSERT_EVENTS_DpNotFound_SIZE(1);
        ASSERT_EVENTS_DpNotFound(0, product.id, product.sec, product.usec);
        this->expectResponse(OP_SET_PRIORITY, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if (priority == product.priority) {
        ASSERT_EVENTS_DpPriorityUnchanged_SIZE(1);
        ASSERT_EVENTS_DpPrioritySet_SIZE(0);
        this->expectResponse(OP_SET_PRIORITY, seq, Fw::CmdResponse::OK);
    } else {
        // The priority changes in the catalog, and the record keeps it
        ASSERT_EVENTS_DpPrioritySet_SIZE(1);
        ASSERT_EVENTS_DpPrioritySet(0, product.id, product.sec, product.usec, product.priority, priority);
        product.priority = priority;
        product.recorded = true;
        product.recordPriority = priority;
        product.recordTransmitted = false;
        this->expectResponse(OP_SET_PRIORITY, seq, Fw::CmdResponse::OK);
    }
    this->check();
}

bool DpCatalogRulesTester::Catalog__Delete__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__Delete__action() {
    this->begin();
    const U32 seq = ++this->m_seq;
    const U32 index = this->pickProduct(STest::Pick::lowerUpper(0, 9) != 0);
    Product& product = this->m_products[index];
    this->sendCmd_DELETE_DP(RULES_INSTANCE, seq, product.id, product.sec, product.usec);
    this->dispatch();
    const bool recorded = this->m_built && product.recorded;
    if (this->m_hasCurrent && (this->m_current == index)) {
        ASSERT_EVENTS_DpInFlight_SIZE(1);
        ASSERT_EVENTS_DpDeleted_SIZE(0);
        this->expectResponse(OP_DELETE, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if ((!product.inCatalog) && (!recorded)) {
        ASSERT_EVENTS_DpNotFound_SIZE(1);
        ASSERT_EVENTS_DpDeleted_SIZE(0);
        this->expectResponse(OP_DELETE, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        // The file, the entry in the catalog and the record all go
        ASSERT_EVENTS_DpDeleted_SIZE(1);
        if (product.inCatalog) {
            product.inCatalog = false;
            this->m_pendingFiles--;
            this->m_pendingBytes -= product.size;
        }
        if (recorded) {
            product.recorded = false;
        }
        product.onDisk = false;
        product.corrupt = false;
        ASSERT_NE(0, access(product.name.c_str(), F_OK));
        this->expectResponse(OP_DELETE, seq, Fw::CmdResponse::OK);
    }
    this->check();
}

bool DpCatalogRulesTester::Catalog__Retransmit__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__Retransmit__action() {
    this->begin();
    const U32 seq = ++this->m_seq;
    const U32 index = this->pickProduct(STest::Pick::lowerUpper(0, 9) != 0);
    Product& product = this->m_products[index];
    this->sendCmd_RETRANSMIT_DP(RULES_INSTANCE, seq, product.id, product.sec, product.usec);
    this->dispatch();
    DpCatalog_RetransmitRejectReason reason = DpCatalog_RetransmitRejectReason::FILE_ERROR;
    bool rejected = true;
    if (!this->m_built) {
        reason = DpCatalog_RetransmitRejectReason::NOT_BUILT;
    } else if (this->m_hasCurrent && (this->m_current == index)) {
        reason = DpCatalog_RetransmitRejectReason::IN_FLIGHT;
    } else if (product.inCatalog) {
        reason = DpCatalog_RetransmitRejectReason::PENDING;
    } else if (!product.onDisk) {
        reason = DpCatalog_RetransmitRejectReason::NOT_FOUND;
    } else {
        // The file is read again, without its record
        rejected = !this->processFile(index, false);
    }
    if (rejected) {
        ASSERT_EVENTS_DpRetransmitError_SIZE(1);
        ASSERT_EVENTS_DpRetransmitError(0, product.id, product.sec, product.usec, reason);
        ASSERT_EVENTS_DpRetransmitScheduled_SIZE(0);
        this->expectResponse(OP_RETRANSMIT, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        ASSERT_EVENTS_DpRetransmitScheduled_SIZE(1);
        ASSERT_EVENTS_DpRetransmitScheduled(0, product.name.c_str(), product.priority);
        product.recorded = true;
        product.recordPriority = product.priority;
        product.recordTransmitted = false;
        this->expectResponse(OP_RETRANSMIT, seq, Fw::CmdResponse::OK);
        this->resumeIfRemainActive();
    }
    this->check();
}

bool DpCatalogRulesTester::Catalog__Ping__precondition() const {
    return true;
}

void DpCatalogRulesTester::Catalog__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

namespace {

//! Write a file of the size of a data product with no data, whose bytes the caller chooses
void writeBytes(const std::string& name, const std::vector<U8>& bytes) {
    std::ofstream stream(name, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    ASSERT_TRUE(stream.good());
}

}  // namespace

// The allocator gives no memory: the component refuses to work
TEST(DpCatalogRules, NoMemory) {
    LimitedAllocator allocator(0);
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    tester.checkBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertNoMemory(1);
    tester.checkStart(Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertNoMemory(1);
    tester.addFile(tester.productName(0));
    tester.assertNoMemory(1);
}

// The older form of the configuration call gives a component that works
TEST(DpCatalogRules, PlainArrayConfiguration) {
    REQUIREMENT("SVC-DPCAT-001");
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configureWithPlainArray(allocator);
    tester.writeFile(0, 1, 10, false, false);
    tester.writeFile(1, 1, 10, false, false);
    tester.checkBuild(Fw::CmdResponse::OK);
    tester.assertAdded(2);
}

// The allocator gives room for two records: the catalog holds two products
TEST(DpCatalogRules, LimitedMemory) {
    LimitedAllocator allocator(2);
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    // Products 0, 2 and 4 are in the first directory
    tester.writeFile(0, 1, 10, false, false);
    tester.writeFile(2, 1, 10, false, false);
    tester.writeFile(4, 1, 10, false, false);
    tester.checkBuild(Fw::CmdResponse::OK);
    tester.assertAdded(2);
    tester.assertCatalogFull(1);
    // There is no room for one more
    tester.writeFile(1, 1, 10, false, false);
    tester.addFile(tester.productName(1));
    tester.assertAdded(0);
    tester.assertDpCatalogFull(1);
}

// The record of a product whose file is gone gives its place to another product
TEST(DpCatalogRules, StateFileSlotReuse) {
    REQUIREMENT("SVC-DPCAT-005");
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    tester.writeFile(0, 1, 10, false, false);
    tester.checkBuild(Fw::CmdResponse::OK);
    tester.checkStart(Fw::CmdResponse::OK);
    tester.finishFile();
    // The file of the product goes away, and the file of another product comes
    ASSERT_EQ(0, unlink(tester.productName(0).c_str()));
    tester.checkBuild(Fw::CmdResponse::OK);
    tester.writeFile(1, 1, 10, false, false);
    tester.addFile(tester.productName(1));
    tester.assertAdded(1);
    tester.checkStart(Fw::CmdResponse::OK);
    tester.finishFile();
    tester.assertCompleted(1);
    // The new record is in the state file: the product is not sent again
    tester.checkBuild(Fw::CmdResponse::OK);
    tester.assertAdded(0);
    tester.assertSkipped(1);
}

// The state file cannot be opened: the build fails
TEST(DpCatalogRules, StateFileOpenError) {
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    writeBytes(tester.stateFile(), std::vector<U8>(4));
    ASSERT_EQ(0, chmod(tester.stateFile().c_str(), 0));
    tester.checkBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertStateFileOpenError(1);
    // The catalog is not built
    tester.checkStart(Fw::CmdResponse::EXECUTION_ERROR);
}

// The state file is a directory, which cannot be read: the build fails
TEST(DpCatalogRules, StateFileReadError) {
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    ASSERT_EQ(0, mkdir(tester.stateFile().c_str(), 0777));
    tester.checkBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertStateFileReadError(1);
}

// The state file holds a record that is not one: the build fails
TEST(DpCatalogRules, StateFileCorrupted) {
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    // A record for the first directory, whose fields all hold the largest value: the state of the product is not
    // one of the states
    std::vector<U8> record(sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE, 0xFF);
    memset(record.data(), 0, sizeof(FwIndexType));
    writeBytes(tester.stateFile(), record);
    tester.checkBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertFileCorruptedDataError(1);
}

// The state file cannot be written: the component says so, and goes on
TEST(DpCatalogRules, StateFileWriteError) {
    // Only some platforms have a device that is always full
    if (access("/dev/full", W_OK) != 0) {
        GTEST_SKIP() << "/dev/full not available on this platform";
    }
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    tester.writeFile(0, 1, 10, false, false);
    tester.writeFile(1, 2, 10, false, false);
    tester.checkBuild(Fw::CmdResponse::OK);
    // From now on the state file is a device that is always full
    (void)unlink(tester.stateFile().c_str());
    ASSERT_EQ(0, symlink("/dev/full", tester.stateFile().c_str()));
    // The record of a transmitted product is not written
    tester.checkStart(Fw::CmdResponse::OK);
    tester.finishFile();
    tester.assertCompleted(1);
    tester.assertStateFileWriteError(1);
    // The record of a new priority is not written
    tester.checkSetPriority(1, 3, Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertStateFileWriteError(1);
}

// A directory of data products is gone: the build fails
TEST(DpCatalogRules, DirectoryOpenError) {
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    tester.writeFile(0, 1, 10, false, false);
    ASSERT_EQ(0, rmdir(tester.dir(1).c_str()));
    tester.checkBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertDirectoryOpenError(1);
    // The catalog is not built
    tester.checkStart(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(0, mkdir(tester.dir(1).c_str(), 0777));
}

// The names of the files in a directory with a long name do not fit
TEST(DpCatalogRules, LongNames) {
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    // The directory name fits, by ten characters. The paths of the files are kept away from the lengths between
    // the size of a file name and the size of a string, which the file system layer refuses with an assertion
    const std::string start = tester.root() + "/";
    const std::string directory = start + std::string(Fw::FileNameString::STRING_SIZE - 10 - start.size(), 'd');
    ASSERT_EQ(0, mkdir(directory.c_str(), 0777));
    tester.configureWithDirectory(directory, allocator);
    // With a short file name, the name that the component expects for the product does not fit
    tester.writeFile(0, 1, 10, false, false, directory + "/s" DP_EXT);
    // With a long file name, the path does not fit
    tester.writeFile(1, 1, 10, false, false, directory + "/" + std::string(40, 'f') + DP_EXT);
    tester.checkBuild(Fw::CmdResponse::OK);
    tester.assertAdded(0);
    tester.assertFileNameFormatError(2);
}

// Files that the component is told of, and that are not good data products
TEST(DpCatalogRules, BadFiles) {
    REQUIREMENT("SVC-DPCAT-009");
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    tester.checkBuild(Fw::CmdResponse::OK);

    // A name with no directory
    tester.addFile("product" DP_EXT);
    tester.assertDirectoryNotManaged(1);
    // A directory that the component does not manage
    tester.addFile(tester.root() + "/product" DP_EXT);
    tester.assertDirectoryNotManaged(1);
    // A file that does not exist
    tester.addFile(tester.productName(0));
    tester.assertFileSizeError(1);
    // A file that cannot be opened. The component finds this when it asks for the size of the file,
    // so the check that comes after, when it opens the file, never fails on a real file system
    tester.writeFile(0, 1, 10, false, false);
    ASSERT_EQ(0, chmod(tester.productName(0).c_str(), 0));
    tester.addFile(tester.productName(0));
    tester.assertFileSizeError(1);
    tester.assertFileOpenError(0);
    // A directory, which cannot be read
    ASSERT_EQ(0, mkdir(tester.productName(1).c_str(), 0777));
    tester.addFile(tester.productName(1));
    tester.assertFileReadError(1);
    // A file with more data than its header says
    tester.writeFile(2, 1, 10, false, false, "", 3);
    tester.addFile(tester.productName(2));
    tester.assertFileReadError(1);
    // A header with a good checksum, that is not the header of a data product
    {
        std::vector<U8> packet(Fw::DpContainer::MIN_PACKET_SIZE);
        Fw::Buffer buffer(packet.data(), static_cast<Fw::Buffer::SizeType>(packet.size()));
        Fw::DpContainer container(1, buffer);
        container.setDataSize(0);
        container.serializeHeader();
        packet[Fw::DpContainer::Header::PACKET_DESCRIPTOR_OFFSET] ^= 0xFF;
        container.updateHeaderHash();
        container.updateDataHash();
        writeBytes(tester.productName(3), packet);
    }
    tester.addFile(tester.productName(3));
    tester.assertFileHdrDesError(1);
    tester.assertAdded(0);
}

TEST(DpCatalogRules, Random) {
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    REQUIREMENT("SVC-DPCAT-005");
    REQUIREMENT("SVC-DPCAT-006");
    REQUIREMENT("SVC-DPCAT-007");
    REQUIREMENT("SVC-DPCAT-008");
    REQUIREMENT("SVC-DPCAT-009");
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-011");
    STest::Random::seed();
    // The allocator outlives the tester, which gives the memory back
    Fw::MallocAllocator allocator;
    DpCatalogRulesTester tester;
    tester.configure(allocator);
    tester.runRandomScenario(20000);
}

}  // namespace Svc
