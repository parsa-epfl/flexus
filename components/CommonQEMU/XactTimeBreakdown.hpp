#ifndef FLEXUS_XACT_TIME_BREAKDOWN_INCLUDED
#define FLEXUS_XACT_TIME_BREAKDOWN_INCLUDED

#include <algorithm>
#include <core/flexus.hpp>
#include <core/stats.hpp>
#include <core/target.hpp>
#include <core/types.hpp>

namespace nXactTimeBreakdown {

namespace {
const char* kStallNames[] = { "Unknown",
                              "Busy",

                              "Dataflow",
                              "DataflowBubble",

                              "Spin:Busy",
                              "Spin:Stall",
                              "Spin:SBNonEmpty",

                              "Idle:Busy",
                              "Idle:Stall",

                              // WillRaise
                              "WillRaise:Load",
                              "WillRaise:Store",
                              "WillRaise:Store:SBFull",
                              "WillRaise:Store:SBDrain",
                              "WillRaise:Atomic",
                              "WillRaise:Branch",
                              "WillRaise:Branch:ActionPending",
                              "WillRaise:MEMBAR",
                              "WillRaise:Computation",
                              "WillRaise:Synchronizing",
                              "WillRaise:Other",

                              "Load:Forwarded",
                              "Load:L1",
                              "Load:L2",
                              "Load:L2:Instructions",
                              "Load:L2:Data:Private",
                              "Load:L2:Data:Shared:RO",
                              "Load:L2:Data:Shared:RW",
                              "Load:L2:Coherence",
                              "Load:L3",
                              "Load:L3:Instructions",
                              "Load:L3:Data:Private",
                              "Load:L3:Data:Shared:RO",
                              "Load:L3:Data:Shared:RW",
                              "Load:L3:Coherence",
                              "Load:PB",
                              "Load:Local:Cold",
                              "Load:Local:Replacement",
                              "Load:Local:DGP",
                              "Load:Local:Coherence",
                              "Load:Remote:Cold",
                              "Load:Remote:Replacement",
                              "Load:Remote:DGP",
                              "Load:Remote:Coherence:Shared",
                              "Load:Remote:Coherence:Modified",
                              "Load:Remote:Coherence:Invalid",
                              "Load:PeerL1:Coherence:Shared",
                              "Load:PeerL1:Coherence:Modified",
                              "Load:PeerL2:Coherence:Shared",
                              "Load:PeerL2:Coherence:Modified",

                              "Store:Unkown",
                              "Store:Forwarded",
                              "Store:L1",
                              "Store:L2",
                              "Store:L2:Instructions",
                              "Store:L2:Data:Private",
                              "Store:L2:Data:Shared:RO",
                              "Store:L2:Data:Shared:RW",
                              "Store:L2:Coherence",
                              "Store:L3",
                              "Store:L3:Instructions",
                              "Store:L3:Data:Private",
                              "Store:L3:Data:Shared:RO",
                              "Store:L3:Data:Shared:RW",
                              "Store:L3:Coherence",
                              "Store:PB",
                              "Store:Local:Cold",
                              "Store:Local:Replacement",
                              "Store:Local:DGP",
                              "Store:Local:Coherence",
                              "Store:Remote:Cold",
                              "Store:Remote:Replacement",
                              "Store:Remote:DGP",
                              "Store:Remote:Coherence:Shared",
                              "Store:Remote:Coherence:Modified",
                              "Store:Remote:Coherence:Invalid",
                              "Store:PeerL1:Coherence:Shared",
                              "Store:PeerL1:Coherence:Modified",
                              "Store:PeerL2:Coherence:Shared",
                              "Store:PeerL2:Coherence:Modified",
                              "Store:SBFull:L2:Data:Private",
                              "Store:SBFull:L2:Data:Shared",
                              "Store:SBFull:L2:Coherence",
                              "Store:SBFull:L2:Unknown",
                              "Store:SBFull:L3:Data:Private",
                              "Store:SBFull:L3:Data:Shared",
                              "Store:SBFull:L3:Coherence",
                              "Store:SBFull:L3:Unknown",
                              "Store:SBFull:Mem",
                              "Store:SBFull:PeerL1Cache",
                              "Store:SBFull:PeerL2Cache",
                              "Store:SBFull:Other",

                              // Atomic
                              "Atomic:Forwarded",
                              "Atomic:L1",
                              "Atomic:L2",
                              "Atomic:L2:Instructions",
                              "Atomic:L2:Data:Private",
                              "Atomic:L2:Data:Shared:RO",
                              "Atomic:L2:Data:Shared:RW",
                              "Atomic:L2:Coherence",
                              "Atomic:L3",
                              "Atomic:L3:Instructions",
                              "Atomic:L3:Data:Private",
                              "Atomic:L3:Data:Shared:RO",
                              "Atomic:L3:Data:Shared:RW",
                              "Atomic:L3:Coherence",
                              "Atomic:Directory",
                              "Atomic:PB",
                              "Atomic:Local:Cold",
                              "Atomic:Local:Replacement",
                              "Atomic:Local:DGP",
                              "Atomic:Local:Coherence",
                              "Atomic:Remote:Cold",
                              "Atomic:Remote:Replacement",
                              "Atomic:Remote:DGP",
                              "Atomic:Remote:Coherence:Shared",
                              "Atomic:Remote:Coherence:Modified",
                              "Atomic:Remote:Coherence:Invalid",
                              "Atomic:PeerL1:Coherence:Shared",
                              "Atomic:PeerL1:Coherence:Modified",
                              "Atomic:PeerL2:Coherence:Shared",
                              "Atomic:PeerL2:Coherence:Modified",
                              "Atomic:SBDrain",

                              "SideEffect:Atomic",
                              "SideEffect:Load",
                              "SideEffect:Store",
                              "SideEffect:SBDrain",
                              "SideEffect:Speculating",

                              "MMUAccess",

                              "MEMBAR",

                              "EmptyROB:Unknown",
                              "EmptyROB:IStall:PeerL1",
                              "EmptyROB:IStall:L2",
                              "EmptyROB:IStall:PeerL2",
                              "EmptyROB:IStall:L3",
                              "EmptyROB:IStall:Mem",
                              "EmptyROB:IStall:Other",
                              "EmptyROB:Mispredict",
                              "EmptyROB:Sync",
                              "EmptyROB:Resync",
                              "EmptyROB:FailedSpeculation",
                              "EmptyROB:Exception",
                              "EmptyROB:Interrupt",

                              "Branch",
                              "Branch:Blocked:SrcNotReady",
                              "Branch:Blocked:SrcReady:NE:Cond",
                              "Branch:Blocked:SrcReady:NE:Uncond",
                              "Branch:Blocked:SrcReady:NE:IndirectReg",
                              "Branch:Blocked:SrcReady:NE:Call",
                              "Branch:Blocked:SrcReady:NE:Return",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset:PS1Absent",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset:PS1Present",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset:PS1Present:NewStall",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset:PS1Present:ContStall",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset:PS1Present:DirectNotReady",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset:Natural",
                              "Branch:Blocked:SrcReady:NE:Return:OpUnset:Accumulated",
                              "Branch:Blocked:SrcReady:NE:Return:OpSet",
                              "Branch:Blocked:SrcReady:NE:Other",
                              "Branch:Blocked:SrcReady:Executed",
                              "Dataflow:Blocked",

                              "SyncPipe",

                              "FailedSpeculation",
                              "SyncWhileSpeculating",
                              "TSOBReplay",

                              "PrevStallCarryOver",

};
}

namespace Stat = Flexus::Stat;
using Flexus::Core::theFlexus;

enum eCycleClass
{
    kUnknown,
    kBusy,

    // Dataflow dependancy preventing commit
    kDataflow,
    kDataflowBubble,

    // Spin
    kSpin_Busy,
    kSpin_Stall,
    kSpin_SBNonEmpty,

    kIdle_Busy,
    kIdle_Stall,

    // WillRaise
    kWillRaise_Load,
    kWillRaise_Store,
    kWillRaise_Store_SBFull,
    kWillRaise_Store_SBDrain,
    kWillRaise_Atomic,
    kWillRaise_Branch,
    kWillRaise_Branch_ActionPending,
    kWillRaise_MEMBAR,
    kWillRaise_Computation,
    kWillRaise_Synchronizing,
    kWillRaise_Other,

    // Load
    kLoad_Forwarded,
    kLoad_L1,
    kLoad_L2,
    kLoad_L2_Instruction,
    kLoad_L2_Data_Private,
    kLoad_L2_Data_Shared_RO,
    kLoad_L2_Data_Shared_RW,
    kLoad_L2_Coherence,
    kLoad_L3,
    kLoad_L3_Instruction,
    kLoad_L3_Data_Private,
    kLoad_L3_Data_Shared_RO,
    kLoad_L3_Data_Shared_RW,
    kLoad_L3_Coherence,
    kLoad_PB,
    kLoad_Local_Cold,
    kLoad_Local_Replacement,
    kLoad_Local_DGP,
    kLoad_Local_Coherence,
    kLoad_Remote_Cold,
    kLoad_Remote_Replacement,
    kLoad_Remote_DGP,
    kLoad_Remote_Coherence_Shared,
    kLoad_Remote_Coherence_Modified,
    kLoad_Remote_Coherence_Invalid,
    kLoad_PeerL1Cache_Coherence_Shared,
    kLoad_PeerL1Cache_Coherence_Modified,
    kLoad_PeerL2Cache_Coherence_Shared,
    kLoad_PeerL2Cache_Coherence_Modified,

    // Store
    kStore_Unknown,
    kStore_Forwarded,
    kStore_L1,
    kStore_L2,
    kStore_L2_Instruction,
    kStore_L2_Data_Private,
    kStore_L2_Data_Shared_RO,
    kStore_L2_Data_Shared_RW,
    kStore_L2_Coherence,
    kStore_L3,
    kStore_L3_Instruction,
    kStore_L3_Data_Private,
    kStore_L3_Data_Shared_RO,
    kStore_L3_Data_Shared_RW,
    kStore_L3_Coherence,
    kStore_PB,
    kStore_Local_Cold,
    kStore_Local_Replacement,
    kStore_Local_DGP,
    kStore_Local_Coherence,
    kStore_Remote_Cold,
    kStore_Remote_Replacement,
    kStore_Remote_DGP,
    kStore_Remote_Coherence_Shared,
    kStore_Remote_Coherence_Modified,
    kStore_Remote_Coherence_Invalid,
    kStore_PeerL1Cache_Coherence_Shared,
    kStore_PeerL1Cache_Coherence_Modified,
    kStore_PeerL2Cache_Coherence_Shared,
    kStore_PeerL2Cache_Coherence_Modified,
    kStore_BufferFull_L2_Data_Private,
    kStore_BufferFull_L2_Data_Shared,
    kStore_BufferFull_L2_Coherence,
    kStore_BufferFull_L2_Unknown,
    kStore_BufferFull_L3_Data_Private,
    kStore_BufferFull_L3_Data_Shared,
    kStore_BufferFull_L3_Coherence,
    kStore_BufferFull_L3_Unknown,
    kStore_BufferFull_Mem,
    kStore_BufferFull_PeerL1Cache,
    kStore_BufferFull_PeerL2Cache,
    kStore_BufferFull_Other,

    // Atomic
    kAtomic_Forwarded,
    kAtomic_L1,
    kAtomic_L2,
    kAtomic_L2_Instruction,
    kAtomic_L2_Data_Private,
    kAtomic_L2_Data_Shared_RO,
    kAtomic_L2_Data_Shared_RW,
    kAtomic_L2_Coherence,
    kAtomic_L3,
    kAtomic_L3_Instruction,
    kAtomic_L3_Data_Private,
    kAtomic_L3_Data_Shared_RO,
    kAtomic_L3_Data_Shared_RW,
    kAtomic_L3_Coherence,
    kAtomic_Directory,
    kAtomic_PB,
    kAtomic_Local_Cold,
    kAtomic_Local_Replacement,
    kAtomic_Local_DGP,
    kAtomic_Local_Coherence,
    kAtomic_Remote_Cold,
    kAtomic_Remote_Replacement,
    kAtomic_Remote_DGP,
    kAtomic_Remote_Coherence_Shared,
    kAtomic_Remote_Coherence_Modified,
    kAtomic_Remote_Coherence_Invalid,
    kAtomic_PeerL1Cache_Coherence_Shared,
    kAtomic_PeerL1Cache_Coherence_Modified,
    kAtomic_PeerL2Cache_Coherence_Shared,
    kAtomic_PeerL2Cache_Coherence_Modified,
    kAtomic_SBDrain,

    // SideEffect Accesses
    kSideEffect_Atomic,
    kSideEffect_Load,
    kSideEffect_Store,
    kSideEffect_SBDrain,
    kSideEffect_Speculating,

    kMMUAccess,

    // MEMBAR
    kMEMBAR,

    // EmptyROB
    kEmptyROB_Unknown,
    kEmptyROB_IStall_PeerL1,
    kEmptyROB_IStall_L2,
    kEmptyROB_IStall_PeerL2,
    kEmptyROB_IStall_L3,
    kEmptyROB_IStall_Mem,
    kEmptyROB_IStall_Other,
    kEmptyROB_Mispredict,
    kEmptyROB_Sync,
    kEmptyROB_Resync,
    kEmptyROB_FailedSpeculation,
    kEmptyROB_Exception,
    kEmptyROB_Interrupt,

    // Branch
    kBranch,
    kBranch_Blocked_SrcNotReady,
    kBranch_Blocked_SrcReady_NE_Cond,       // codeBranchConditional, codeBranchFPConditional
    kBranch_Blocked_SrcReady_NE_Uncond,     // codeBranchUnconditional
    kBranch_Blocked_SrcReady_NE_IndirectReg,// codeBranchIndirectReg
    kBranch_Blocked_SrcReady_NE_Call,       // codeCALL or codeBranchIndirectCall
    kBranch_Blocked_SrcReady_NE_Return,     // codeRETURN
    kBranch_Blocked_SrcReady_NE_Return_OpUnset,          // codeRETURN: kOperand1 not yet set (ReadXReg not fired)
    kBranch_Blocked_SrcReady_NE_Return_OpUnset_PS1Absent,  // codeRETURN: kOperand1 unset, kPS1 not in operand map
    kBranch_Blocked_SrcReady_NE_Return_OpUnset_PS1Present, // codeRETURN: kOperand1 unset, kPS1 in operand map
    kBranch_Blocked_SrcReady_NE_Return_OpUnset_PS1Present_NewStall,
    kBranch_Blocked_SrcReady_NE_Return_OpUnset_PS1Present_ContStall,
    kBranch_Blocked_SrcReady_NE_Return_OpUnset_PS1Present_DirectNotReady,
    kBranch_Blocked_SrcReady_NE_Return_OpUnset_Natural,
    kBranch_Blocked_SrcReady_NE_Return_OpUnset_Accumulated,
    kBranch_Blocked_SrcReady_NE_Return_OpSet,    // codeRETURN: kOperand1 set but calcAddr not fired
    kBranch_Blocked_SrcReady_NE_Other,      // anything else
    kBranch_Blocked_SrcReady_Executed,
    kDataflow_Blocked,

    // SyncPipe
    kSyncPipe,

    // FailedSpeculation
    kFailedSpeculation,
    kSyncWhileSpeculating,
    kTSOBReplay,

    kPrevStallCarryOver,

    kLastStallClass
};

enum eDiscardCause
{
    ePreserve,
    eDiscard_Resync,
    eDiscard_FailedSpeculation
};

struct TimeXact
{
    uint32_t theTimeClass;
    enum Type
    {
        eSpinRetire,
        eBusyRetire,
        eStall
    } theType;
    uint64_t theCount;
    eCycleClass theCycleClass;
    uint64_t theSequence;
};

struct TimeBreakdown
{
    std::string theSource;
    uint64_t theLastAccountedCycle;
    uint64_t theLastEnqueueSequence;
    int32_t theLastTimeClass;
    Stat::StatCounter theSkippedCycles;

    uint64_t tmpStallCycles;      // for IStall stats
    uint64_t tmpStoreStallCycles; // for IStall stats

    struct TimeClass
    {
        std::string theClassName;

        Stat::StatCounter theCycles;
        Stat::StatCounter theCommits;
        Stat::StatCounter theCommits_Busy;
        Stat::StatCounter theCommits_Spin;
        Stat::StatCounter theDiscards_Resync;
        Stat::StatCounter theDiscards_Resync_Busy;
        Stat::StatCounter theDiscards_Resync_Spin;
        Stat::StatCounter theDiscards_FailedSpec;
        Stat::StatCounter theDiscards_FailedSpec_Busy;
        Stat::StatCounter theDiscards_FailedSpec_Spin;
        std::vector<Stat::StatCounter*> theStallAccumulators;

        TimeClass(std::string const& aSource, std::string const& aClass)
          : theClassName(aClass)
          , theCycles(aSource + ":" + aClass + ":AccountedCycles")
          , theCommits(aSource + ":" + aClass + ":Commits")
          , theCommits_Busy(aSource + ":" + aClass + ":Commits:Busy")
          , theCommits_Spin(aSource + ":" + aClass + ":Commits:Spin")
          , theDiscards_Resync(aSource + ":" + aClass + ":Discards:Resync")
          , theDiscards_Resync_Busy(aSource + ":" + aClass + ":Discards:Resync:Busy")
          , theDiscards_Resync_Spin(aSource + ":" + aClass + ":Discards:Resync:Spin")
          , theDiscards_FailedSpec(aSource + ":" + aClass + ":Discards:FailedSpec")
          , theDiscards_FailedSpec_Busy(aSource + ":" + aClass + ":Discards:FailedSpec:Busy")
          , theDiscards_FailedSpec_Spin(aSource + ":" + aClass + ":Discards:FailedSpec:Spin")
        {
            theStallAccumulators.resize(kLastStallClass);
            for (int32_t i = 0; i < kLastStallClass; ++i) {
                theStallAccumulators[i] = new Stat::StatCounter(aSource + ":" + aClass + ":Bkd:" + kStallNames[i]);
            }
        }

        void applyTransaction(TimeXact const& aTransaction)
        {
            switch (aTransaction.theType) {
                case TimeXact::eStall:
                    theCycles += aTransaction.theCount;
                    (*theStallAccumulators[aTransaction.theCycleClass]) += aTransaction.theCount;
                    break;
                case TimeXact::eSpinRetire:
                    theCommits += aTransaction.theCount;
                    theCommits_Spin += aTransaction.theCount;
                    break;
                case TimeXact::eBusyRetire:
                    theCommits += aTransaction.theCount;
                    theCommits_Busy += aTransaction.theCount;
                    break;
            }
        }

        void applyTransaction(TimeXact const& aTransaction,
                              eCycleClass anAlternateClass,
                              eDiscardCause aDiscardCommits = ePreserve)
        {
            switch (aTransaction.theType) {
                case TimeXact::eStall:
                    theCycles += aTransaction.theCount;
                    if (aTransaction.theCycleClass == kIdle_Busy || aTransaction.theCycleClass == kIdle_Stall) {
                        (*theStallAccumulators[aTransaction.theCycleClass]) += aTransaction.theCount;
                    } else {
                        (*theStallAccumulators[anAlternateClass]) += aTransaction.theCount;
                    }
                    break;
                case TimeXact::eSpinRetire:
                    switch (aDiscardCommits) {
                        case ePreserve:
                            theCommits += aTransaction.theCount;
                            theCommits_Spin += aTransaction.theCount;
                            break;
                        case eDiscard_Resync:
                            theDiscards_Resync += aTransaction.theCount;
                            theDiscards_Resync_Spin += aTransaction.theCount;
                            break;
                        case eDiscard_FailedSpeculation:
                            theDiscards_FailedSpec += aTransaction.theCount;
                            theDiscards_FailedSpec_Spin += aTransaction.theCount;
                            break;
                    }
                    break;
                case TimeXact::eBusyRetire:
                    switch (aDiscardCommits) {
                        case ePreserve:
                            theCommits += aTransaction.theCount;
                            theCommits_Busy += aTransaction.theCount;
                            break;
                        case eDiscard_Resync:
                            theDiscards_Resync += aTransaction.theCount;
                            theDiscards_Resync_Busy += aTransaction.theCount;
                            break;
                        case eDiscard_FailedSpeculation:
                            theDiscards_FailedSpec += aTransaction.theCount;
                            theDiscards_FailedSpec_Busy += aTransaction.theCount;
                            break;
                    }
                    break;
            }
        }
    };

    std::vector<TimeClass*> theClasses;
    std::list<TimeXact> theTransactionQueue;

    TimeBreakdown(std::string const& aSource)
      : theSource(aSource)
      , theSkippedCycles(aSource + ":SkippedCycles")
    {
        theLastAccountedCycle  = 0;
        theLastEnqueueSequence = 0;
        theLastTimeClass       = 0;

        tmpStallCycles      = 0; // for IStall stats
        tmpStoreStallCycles = 0; // for IStall stats
    }

    void skipCycle()
    {
        // Advance theLastAccountedCycle by one to "skip" a cycle from the next
        // accounting - do not create a transaction for the cycle
        theLastAccountedCycle++;
        theSkippedCycles++;
    }

    uint32_t addClass(std::string const& aClass)
    {
        theClasses.push_back(new TimeClass(theSource, aClass));
        return theClasses.size() - 1;
    }

    void enqueueTransaction(TimeXact const& aTransaction)
    {
        if (!theTransactionQueue.empty()) {
            DBG_Assert(aTransaction.theSequence >= theTransactionQueue.back().theSequence);
        }
        theTransactionQueue.push_back(aTransaction);
    }

    void applyTransactions(uint64_t aStopSequenceNumber)
    {
        while (!theTransactionQueue.empty() && theTransactionQueue.front().theSequence <= aStopSequenceNumber) {
            theClasses[theTransactionQueue.front().theTimeClass]->applyTransaction(theTransactionQueue.front());
            theTransactionQueue.pop_front();
        }
    }

    void modifyAndApplyTransactions(uint64_t aStopSequenceNumber,
                                    eCycleClass anAlternateClass,
                                    eDiscardCause aDiscardCommits = ePreserve)
    {
        while (!theTransactionQueue.empty() && theTransactionQueue.front().theSequence <= aStopSequenceNumber) {
            theClasses[theTransactionQueue.front().theTimeClass]->applyTransaction(theTransactionQueue.front(),
                                                                                   anAlternateClass,
                                                                                   aDiscardCommits);
            theTransactionQueue.pop_front();
        }
    }
    void modifyAndApplyTransactionsBackwards(uint64_t aStopSequenceNumber,
                                             eCycleClass anAlternateClass,
                                             eDiscardCause aDiscardCommits = ePreserve)
    {
        while (!theTransactionQueue.empty() && theTransactionQueue.back().theSequence >= aStopSequenceNumber) {
            theClasses[theTransactionQueue.back().theTimeClass]->applyTransaction(theTransactionQueue.back(),
                                                                                  anAlternateClass,
                                                                                  aDiscardCommits);
            theTransactionQueue.pop_back();
        }
    }
    void modifyAndApplyAllTransactions(eCycleClass anAlternateClass, eDiscardCause aDiscardCommits = ePreserve)
    {
        while (!theTransactionQueue.empty()) {
            theClasses[theTransactionQueue.front().theTimeClass]->applyTransaction(theTransactionQueue.front(),
                                                                                   anAlternateClass,
                                                                                   aDiscardCommits);
            theTransactionQueue.pop_front();
        }
    }

    // for IStall and mispredict stats
    uint64_t getTmpStallCycles(void) { return tmpStallCycles; }
    uint64_t subtTmpStallCycles(uint64_t aCycles)
    {
        if (aCycles < tmpStallCycles) {
            tmpStallCycles -= aCycles;
            return aCycles;
        } else {
            return tmpStallCycles;
        }
    }

    uint64_t accumulateStoreCyclesTmp(void)
    {
        uint64_t cycles       = theFlexus->cycleCount() - theLastAccountedCycle;
        theLastAccountedCycle = theFlexus->cycleCount();
        tmpStoreStallCycles += cycles;
        return cycles;
    }
    uint64_t commitAccumulatedStoreCycles(eCycleClass aCycleClass)
    {
        uint64_t retCycles  = stall(aCycleClass, tmpStoreStallCycles);
        tmpStoreStallCycles = 0;
        return retCycles;
    }
    uint64_t commitAccumulatedStoreCycles(eCycleClass aCycleClass, uint64_t aCycles)
    {
        return stall(aCycleClass, aCycles);
    }

    uint64_t accumulateCyclesTmp(void)
    {
        uint64_t cycles       = theFlexus->cycleCount() - theLastAccountedCycle;
        theLastAccountedCycle = theFlexus->cycleCount();
        tmpStallCycles += cycles;
        return cycles;
    }
    uint64_t commitAccumulatedCycles(eCycleClass aCycleClass)
    {
        uint64_t retCycles = stall(aCycleClass, tmpStallCycles);
        tmpStallCycles     = 0;
        return retCycles;
    }
    uint64_t commitAccumulatedCycles(eCycleClass aCycleClass, uint64_t aCycles) { return stall(aCycleClass, aCycles); }

    // Drain any accumulated gap beyond 1 cycle into kPrevStallCarryOver,
    // then set theLastAccountedCycle to exactly 1 behind current so
    // the subsequent 1-arg stall() call charges exactly 1 cycle.
    void forceSync()
    {
        uint64_t current = theFlexus->cycleCount();
        if (current > theLastAccountedCycle + 1) {
            stall(kPrevStallCarryOver, current - theLastAccountedCycle - 1);
            theLastAccountedCycle = current - 1;
        }
    }

    // Drain any accumulated gap beyond 1 cycle into kPrevStallCarryOver,
    // then set theLastAccountedCycle to exactly 1 behind current so
    // the subsequent 1-arg stall() call charges exactly 1 cycle.
    void forceSync()
    {
        uint64_t current = theFlexus->cycleCount();
        if (current > theLastAccountedCycle + 1) {
            stall(kPrevStallCarryOver, current - theLastAccountedCycle - 1);
            theLastAccountedCycle = current - 1;
        }
    }

    // Enqueue stall cycles
    uint64_t stall(eCycleClass aCycleClass)
    {
        uint64_t cycles       = theFlexus->cycleCount() - theLastAccountedCycle;
        theLastAccountedCycle = theFlexus->cycleCount();
        stall(aCycleClass, cycles);
        return cycles;
    }
    uint64_t stall(eCycleClass aCycleClass, uint64_t aNumCycles)
    {
        TimeXact xact;
        xact.theType       = TimeXact::eStall;
        xact.theTimeClass  = theLastTimeClass;
        xact.theCount      = aNumCycles;
        xact.theCycleClass = aCycleClass;
        xact.theSequence   = theLastEnqueueSequence;
        enqueueTransaction(xact);
        return aNumCycles;
    }

    int64_t retire(eCycleClass aPrecedingStallClass, uint64_t anInsnSequence, int32_t aTimeClass, bool isSpin)
    {
        bool count_retire_cycle = false;
        int64_t stall_cycles    = 0;
        theLastTimeClass        = aTimeClass;
        if (theLastAccountedCycle != theFlexus->cycleCount()) {
            count_retire_cycle = true;
            stall_cycles       = theFlexus->cycleCount() - theLastAccountedCycle - 1;
            if (stall_cycles > 0) { stall(aPrecedingStallClass, stall_cycles); }
        }
        instruction(anInsnSequence, isSpin);
        if (count_retire_cycle) {
            if (aPrecedingStallClass == kIdle_Stall) {
                stall(kIdle_Busy, 1);
            } else {
                if (isSpin) {
                    stall(kSpin_Busy, 1);
                } else {
                    stall(kBusy, 1);
                }
            }
        }
        theLastAccountedCycle = theFlexus->cycleCount();
        return stall_cycles;
    }

    void instruction(uint64_t anInsnSequence, bool isSpin)
    {
        TimeXact xact;
        if (isSpin) {
            xact.theType = TimeXact::eSpinRetire;
        } else {
            xact.theType = TimeXact::eBusyRetire;
        }
        xact.theTimeClass      = theLastTimeClass;
        xact.theCount          = 1;
        xact.theCycleClass     = kUnknown;
        xact.theSequence       = anInsnSequence;
        theLastEnqueueSequence = anInsnSequence;
        enqueueTransaction(xact);
    }
};

} // namespace nXactTimeBreakdown

#endif // FLEXUS_XACT_TIME_BREAKDOWN_INCLUDED
