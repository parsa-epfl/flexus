#include "core/flexus.hpp"

#include "core/boost_extensions/padded_string_cast.hpp"
#include "core/component.hpp"
#include "core/configuration.hpp"
#include "core/debug/debug.hpp"
#include "core/drive_reference.hpp"
#include "core/exception.hpp"
#include "core/performance/profile.hpp"
#include "core/qemu/configuration_api.hpp"
#include "core/qemu/qmp_api.hpp"
#include "core/qemu/mai_api.hpp"
#include "core/stats.hpp"
#include "core/target.hpp"
#include "components/uArch/CoreModel/bbv.hpp"
#include "components/Decoder/BitManip.hpp"
#include "core/checkpoint/json.hpp"

#include <boost/iostreams/filter/gzip.hpp>
#include <boost/iostreams/filtering_stream.hpp>
#include <boost/algorithm/string.hpp>
#include <chrono>
#include <ctime>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>

static std::string config_file;

namespace Flexus {
namespace Core {

using Flexus::Wiring::theDrive;
using namespace std::chrono;
using json = nlohmann::json;

class FlexusImpl : public FlexusInterface
{
  private:
    uint64_t cpu_watchdog_timeout;
    std::vector<uint32_t> cpu_watchdogs;

    bool theInitialized;
    uint64_t theCycleCount;
    uint64_t theStatInterval;
    uint64_t theStopCycle;
    uint64_t cycle_delay_log;
    Stat::StatCounter theCycleCountStat;

    typedef std::vector<std::function<void()>> void_fn_vector;
    void_fn_vector theTerminateFunctions;

    bool theQuiesceRequested;
    bool paused;

    std::list<std::pair<uint64_t, std::string>> dbgOverrides;

    // ASID tracking
    std::vector<uint16_t> theCoreASIDs;    // Current ASID for each core
    bool theASIDChanged;                   // Dirty flag - true if any change since last write
    bool theASIDInitialized;

  public:
    // Initialization functions
    void initializeComponents();

    // The main cycle function
    void doCycle();
    void setCycle(uint64_t cycle);
    void advanceCycles(uint32_t aCycleCount);
    index_t invokeDrives(index_t iter_idx);

    // Simulator state inquiry
    bool quiescing() const { return theQuiesceRequested; }
    uint64_t cycleCount() const { return theCycleCount; }
    bool initialized() const { return theInitialized; }

    // Watchdog Functions
    void check_cpu_watchdogs(void);
    void reset_core_watchdog(uint32_t);

    // Flexus command line interface
    void setStopCycle(uint64_t aValue);
    void setStatInterval(uint64_t aValue);
    void set_log_delay(uint64_t aValue);
    void parseConfiguration(std::string const& aFilename);
    void writeMeasurement(std::string const& aMeasurement, std::string const& aFilename);
    void doLoad(std::string const& aDirName);
    void doSave(std::string const& aDirName);
    void setDebug(std::string const& aDebugSeverity);
    void setDebugOverride();
    void terminateSimulation();

    void pause();
    void resume();
    bool isPaused();
    // ASID tracking interface
    void initializeASIDList();
    bool isASIDInitialized() const { return theASIDInitialized; }
    void notifyASIDChange(int core_id, uint16_t new_asid);

  public:
    FlexusImpl(Qemu::API::conf_object_t* anObject)
      : cpu_watchdog_timeout(300000)
      , theInitialized(false)
      , theCycleCount(0)
      , theStatInterval(10000)
      , theStopCycle(2000000000)
      , cycle_delay_log(0)
      , theCycleCountStat("sys-cycles")
      , theQuiesceRequested(false)
      , paused(false)
      , theASIDChanged(false)
      , theASIDInitialized(false)
    {
        Flexus::Dbg::Debugger::theDebugger->connectCycleCount(&theCycleCount, &cycle_delay_log);
    }
    virtual ~FlexusImpl() {}
};

void
FlexusImpl::setCycle(uint64_t cycle)
{
    theCycleCount = cycle;
    theStopCycle += cycle;
    cycle_delay_log += cycle;
}

void FlexusImpl::pause()
{
    paused = true;
    // TODO see if you need to add in qemu calls here too
}

void FlexusImpl::resume()
{
    paused = false;
    // Call tick to let host timers fire and avoid immediately pausing again
}
bool FlexusImpl::isPaused()
{
    return paused;
}

void
FlexusImpl::initializeComponents()
{
    DBG_(VVerb, (<< "Inititializing Flexus components..."));
    Stat::getStatManager()->initialize();
    parseConfiguration(config_file);
    ConfigurationManager::getConfigurationManager().checkAllOverrides();
    ComponentManager::getComponentManager().initComponents();
    theInitialized = true;

    cpu_watchdogs.reserve(ComponentManager::getComponentManager().systemWidth());

    for (std::size_t i{ 0 }; i < ComponentManager::getComponentManager().systemWidth(); i++)
        cpu_watchdogs.push_back(0);

    // Initialize ASID tracking after all components are ready
    initializeASIDList();
}

void
FlexusImpl::advanceCycles(index_t aCycleCount)
{

    static uint64_t advanced_cycle_count = 0;

    theCycleCount += aCycleCount;
    theCycleCountStat += aCycleCount;
    advanced_cycle_count += aCycleCount;

    for (int i = 0; i < aCycleCount; i++) {
        Qemu::API::qemu_api.tick(false);
        // Pause might be called by virtual timer after updating time, go on busy wait until pause is removed
        // TODO(perf): this busy-wait burns a full host core for the entire MNQ pause (a peer's whole
        // quantum, seconds of wall-clock) — measured ~80% CPU on an otherwise-idle phantom node.
        // tick(true) is time-neutral (libqflex_tick gates BOTH icount advance and warp/deadline on
        // !paused), so sleeping between iterations changes no simulation semantics, only wall-clock
        // wake-up latency (<=50us vs multi-second pauses). Suggested:
        //     Qemu::API::qemu_api.tick(true);
        //     std::this_thread::sleep_for(std::chrono::microseconds(50));  // + <thread>, <chrono>
        // Also: `paused` (member, line ~54) is a plain bool written by the QEMU main thread and read
        // here — should be std::atomic<bool> (today saved only by tick() being an opaque call).
        while (isPaused()) {
            // Make sure timers are still called but time not advanced
            Qemu::API::qemu_api.tick(true);
        }
    }

    if (dbgOverrides.size()) {
        auto &front = dbgOverrides.front();

        if (front.first <= theCycleCount) {
            setDebug(front.second);
            dbgOverrides.pop_front();
        }
    }

    if ((theStopCycle > 0) && (theCycleCount >= theStopCycle)) {
        if (Flexus::Qemu::API::qemu_api.can_stop()){
            DBG_(Dev, (<< "Reached target cycle count. Ending simulation."));
            terminateSimulation();
        }
    }

    static uint64_t last_stats = 0;
    if ((theStatInterval && (advanced_cycle_count - last_stats >= theStatInterval)) || theASIDChanged) {
        DBG_(Dev, Core()(<< "Saving stats at: " << theCycleCount));
        std::string report_name =
          "all.measurement." + boost::padded_string_cast<10, '0'>(advanced_cycle_count) + ".log";
        writeMeasurement("all", report_name);
        if (theStatInterval && (advanced_cycle_count - last_stats >= theStatInterval)) {
            last_stats = advanced_cycle_count;
        }
    }

    Flexus::Dbg::Debugger::theDebugger->checkAt();

    Stat::getStatManager()->tick(aCycleCount);
}

index_t
FlexusImpl::invokeDrives(index_t iter_idx)
{
    return theDrive.doCycle(iter_idx);
}

void
FlexusImpl::doCycle()
{
    FLEXUS_PROFILE();
    // Frequencies are normalized to base 10
    for(index_t iter_idx = 0; iter_idx < 10; iter_idx++) {
        if (isPaused()){
            break;
        }
        FLEXUS_DBG("--------------START FLEXUS CYCLE " << theCycleCount << " ------------------------");
        index_t advanceBy = 0;
        uint64_t oldCount = theCycleCount;
        advanceBy = invokeDrives(iter_idx);

        advanceCycles(advanceBy);

        // Check the watchdog only every 255 cycles
        bool hasItBeen255Cycles = (theCycleCount & 0xFF) < (oldCount & 0xFF);
        if (hasItBeen255Cycles) check_cpu_watchdogs();

        FLEXUS_DBG("--------------FINISH FLEXUS CYCLE " << theCycleCount - 1 << " ------------------------");
    }
}

void
FlexusImpl::check_cpu_watchdogs()
{
    for (auto& watchdog : cpu_watchdogs) {
        DBG_Assert(watchdog < cpu_watchdog_timeout,
                   Core()(<< "Watchdog timer(" << cpu_watchdog_timeout << ") expired.  No progress by CPU for "
                          << watchdog << " cycles"));
        watchdog += 255; // incrementing by 255 because we check this function only every 0xFF cycles
    }
}

void
FlexusImpl::reset_core_watchdog(uint32_t core_idx)
{
    DBG_Assert(core_idx < cpu_watchdogs.size(), (<< "More core that watchdog"));
    cpu_watchdogs[core_idx] = 0;
}

void
FlexusImpl::set_log_delay(uint64_t aValue)
{
    cycle_delay_log = aValue;
    DBG_(Dev, Set((Source) << "flexus")(<< "Set LOG delay to : " << cycle_delay_log));
}

void
FlexusImpl::setStopCycle(uint64_t aValue)
{
    theStopCycle = aValue;
    DBG_(Dev, Set((Source) << "flexus")(<< "Set STOP to : " << theStopCycle));
}

void
FlexusImpl::setStatInterval(uint64_t aValue)
{
    theStatInterval = aValue;
    DBG_(Dev, Set((Source) << "flexus")(<< "Set STAT interval to : " << theStatInterval));
}

void
FlexusImpl::parseConfiguration(std::string const& aFilename)
{
    std::ifstream in(aFilename.c_str());
    ConfigurationManager::getConfigurationManager().parseConfiguration(in);
}

void
FlexusImpl::writeMeasurement(std::string const& aMeasurement, std::string const& aFilename)
{
    std::ofstream out(aFilename.c_str());
    Stat::getStatManager()->printMeasurement(aMeasurement, out);
    out.close();

    // Generate ASID snapshot
    std::string asidFilename = aFilename;
    size_t extPos = asidFilename.rfind(".log");
    if (extPos != std::string::npos) {
        asidFilename.replace(extPos, 4, ".asid.json");
    } else {
        asidFilename += ".asid.json";
    }

    // Generate ASID snapshot JSON
    json snapshot;
    snapshot["cycle"] = theCycleCount;
    snapshot["cores"] = json::array();

    for (size_t i = 0; i < theCoreASIDs.size(); ++i) {
        snapshot["cores"].push_back({
            {"core_id", i},
            {"asid", theCoreASIDs[i]}
        });
    }

    std::ofstream asidOut(asidFilename.c_str());
    asidOut << std::setw(2) << snapshot << std::endl;
    asidOut.close();

    // std::string bbvFilename = aFilename;
    // extPos = bbvFilename.rfind(".log");
    // if (extPos != std::string::npos) {
    //     bbvFilename.replace(extPos, 4, ".bbv.json");
    // } else {
    //     bbvFilename += ".bbv.json";
    // }
    // std::ofstream bbvOut(bbvFilename.c_str());
    // nuArch::BBVTracker::dumpAllBBV(bbvOut);
    // bbvOut.close();

    std::string csvFilename = aFilename;
    extPos = csvFilename.rfind(".log");
    if (extPos != std::string::npos) {
        csvFilename.replace(extPos, 4, ".csv");
    } else {
        csvFilename += ".csv";
    }
    Flexus::Qemu::API::qemu_api.notify_save_statistics(csvFilename.c_str());

    // Reset ASID changed flag after writing measurement
    theASIDChanged = false;
}

void
FlexusImpl::doLoad(std::string const& aDirName)
{
    DBG_(Crit, (<< "Loading Flexus state from subdirectory " << aDirName));
    ComponentManager::getComponentManager().doLoad(aDirName);
}

void
FlexusImpl::doSave(std::string const& aDirName)
{
    DBG_(Crit, (<< "Saving Flexus state in subdirectory " << aDirName));
    ComponentManager::getComponentManager().doSave(aDirName);
}
void
FlexusImpl::setDebug(std::string const& aDebugSeverity)
{
    if (aDebugSeverity.compare("crit") == 0 || aDebugSeverity.compare("critical") == 0) {
        Flexus::Dbg::Debugger::theDebugger->setMinSev(Dbg::Severity(DBG_internal_Sev_to_int(Crit)));
        DBG_(Dev, (<< "Switched to Crit debugging."));
    } else if (aDebugSeverity.compare("dev") == 0 || aDebugSeverity.compare("development") == 0) {
        Flexus::Dbg::Debugger::theDebugger->setMinSev(Dbg::Severity(DBG_internal_Sev_to_int(Dev)));
        DBG_(Dev, (<< "Switched to Dev debugging."));
    } else if (aDebugSeverity.compare("trace") == 0) {
        Flexus::Dbg::Debugger::theDebugger->setMinSev(Dbg::Severity(DBG_internal_Sev_to_int(Trace)));
        DBG_(Dev, (<< "Switched to Trace debugging."));
    } else if (aDebugSeverity.compare("iface") == 0 || aDebugSeverity.compare("interface") == 0) {
        Flexus::Dbg::Debugger::theDebugger->setMinSev(Dbg::Severity(DBG_internal_Sev_to_int(Iface)));
        DBG_(Dev, (<< "Switched to Iface debugging."));
    } else if (aDebugSeverity.compare("verb") == 0 || aDebugSeverity.compare("verbose") == 0) {
        Flexus::Dbg::Debugger::theDebugger->setMinSev(Dbg::Severity(DBG_internal_Sev_to_int(Verb)));
        DBG_(Dev, (<< "Switched to Verb debugging."));
    } else if (aDebugSeverity.compare("vverb") == 0 || aDebugSeverity.compare("veryverbose") == 0) {
        Flexus::Dbg::Debugger::theDebugger->setMinSev(Dbg::Severity(DBG_internal_Sev_to_int(VVerb)));
        DBG_(Dev, (<< "Switched to VVerb debugging."));
    } else if (aDebugSeverity.compare("inv") == 0 || aDebugSeverity.compare("invocation") == 0) {
        Flexus::Dbg::Debugger::theDebugger->setMinSev(Dbg::Severity(DBG_internal_Sev_to_int(Inv)));
        DBG_(Dev, (<< "Switched to Inv debugging."));
    } else {
        std::cout << "Unknown debug severity: " << aDebugSeverity << ". Severity unchanged." << std::endl;
    }
}

void FlexusImpl::setDebugOverride() {
    char *args = getenv("FLEXUS_DBG_OVERRIDE");

    if (args == NULL)
        return;

    std::string line(args);
    std::vector<std::string> strs;

    boost::split(strs, line, boost::is_any_of(" \t\""), boost::token_compress_on);

    for (const auto &str: strs) {
        auto pos = str.find(':');

        if (pos == std::string::npos)
            continue;

        dbgOverrides.emplace_back(std::stol(str.substr(0, pos)), str.substr(pos + 1));
    }
}

// Helper function to read ASID from a QEMU CPU
static uint16_t readASIDFromCPU(Flexus::Qemu::Processor& cpu) {
    auto TCR_EL1 = cpu.read_register(Flexus::Qemu::API::TCR, 1);  // EL1
    auto A1bit = extract64(TCR_EL1, 22, 1);
    if (A1bit) {
        auto TTBR1_EL1 = cpu.read_register(Flexus::Qemu::API::TTBR1, 1);  // EL1
        return extract64(TTBR1_EL1, 48, 16);
    } else {
        auto TTBR0_EL1 = cpu.read_register(Flexus::Qemu::API::TTBR0, 1);  // EL1
        return extract64(TTBR0_EL1, 48, 16);
    }
}

void FlexusImpl::initializeASIDList() {
    size_t numCores = Flexus::Qemu::API::qemu_api.get_num_cores();
    theCoreASIDs.resize(numCores, 0);
    // Read initial ASIDs from all QEMU CPUs
    for (size_t i = 0; i < numCores; ++i) {
        auto cpu = Flexus::Qemu::Processor::getProcessor(i);
        theCoreASIDs[i] = readASIDFromCPU(cpu);
    }
    theASIDInitialized = true;
    theASIDChanged = false;
}

void FlexusImpl::notifyASIDChange(int core_id, uint16_t new_asid) {
    if (core_id >= 0 && core_id < static_cast<int>(theCoreASIDs.size())) {
        theCoreASIDs[core_id] = new_asid;
        theASIDChanged = true;
    }
}

void
FlexusImpl::terminateSimulation()
{
    system_clock::time_point now(system_clock::now());
    auto tt = system_clock::to_time_t(now);
    DBG_(Dev, Core()(<< "Terminating simulation. Timestamp: " << std::asctime(std::localtime(&tt))));
    DBG_(Dev, Core()(<< "Saving final mesurments"));
    ;
    for (void_fn_vector::iterator iter = theTerminateFunctions.begin(); iter != theTerminateFunctions.end(); ++iter) {
        (*iter)();
    }

    Flexus::Stat::getStatManager()->finalize();

    ComponentManager::getComponentManager().finalizeComponents();

    writeMeasurement("all", "all.measurement.end.log");
    Flexus::Qemu::API::qemu_api.stop("Simulation terminated by flexus.");
    exit(0);
}

class Flexus_Obj : public Flexus::Qemu::AddInObject<FlexusImpl>
{
    typedef Flexus::Qemu::AddInObject<FlexusImpl> base;

  public:
    static const Flexus::Qemu::Persistence class_persistence = Flexus::Qemu::Session;
    static std::string className() { return "Flexus"; }
    static std::string classDescription() { return "Flexus main class"; }

    Flexus_Obj()
      : base()
    {
    }
    Flexus_Obj(Flexus::Qemu::API::conf_object_t* anObject)
      : base(anObject)
    {
    }
    Flexus_Obj(FlexusImpl* anImpl)
      : base(anImpl)
    {
    }

    template<class Class>
    static void defineClass(Class& aC)
    {
        //	aClass = aClass; // normally, command definitions would go here
        // Don't think above does anything
        // in order to add commands to the QEMU command line to interface
        // with Flexus. But we haven't gotten around to this yet, because
        // we're awesome.
    }
};

typedef Qemu::Factory<Flexus_Obj> FlexusFactory;

Flexus_Obj theFlexusObj;
FlexusFactory* theFlexusFactory;
FlexusInterface* theFlexus = 0; // This is initialized from startup.cpp

void
setCfg(const char* aFile)
{
    config_file = aFile;
}

// Might not be best.
void
initFlexus()
{
    theFlexus->initializeComponents();
}

void
deinitFlexus()
{
    DBG_(VVerb, (<< "Cleaning up Flexus"));

    if (theFlexusFactory) delete theFlexusFactory;
}

void
PrepareFlexusObject()
{
    Core::theFlexusFactory = new FlexusFactory();
}

void
CreateFlexusObject()
{
    theFlexusObj = Core::theFlexusFactory->create("flexus");
    theFlexus    = &Core::theFlexusObj;
    if (!theFlexus) { DBG_Assert(false, (<< "Unable to create Flexus object in Simics")); }
}

void
flexus_qmp(int aCMD, const char* anArgs)
{
    qmp_flexus_cmd_t cmd = (qmp_flexus_cmd_t)(aCMD);

    try {

        qmp_flexus_i& q = qmp(cmd);

        if (anArgs != NULL)
            q.execute(static_cast<string>(anArgs));
        else
            q.execute("");

    } catch (qmp_not_implemented& e) {
        DBG_(Crit, (<< "QMP call not implemented!"));
    }
}

} // namespace Core
} // namespace Flexus
