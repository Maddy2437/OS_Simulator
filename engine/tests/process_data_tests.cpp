#include "process/ProcessTable.hpp"
#include "process/ReadyQueue.hpp"
#include <gtest/gtest.h>
#include <type_traits>

namespace kernelx {
static_assert(!std::is_convertible_v<int, ProcessId>);
static_assert(!std::is_copy_constructible_v<ProcessControlBlock>);

TEST(Pcb, NewProcessOwnsMetadataAndHasNoExecutionHistory) {
    ProcessConfig config{"editor", 12, 4, 8192, IoPlan{3, 7}};
    ProcessControlBlock pcb(ProcessId{2}, ProcessId{1}, config, 5);
    EXPECT_EQ(pcb.state, ProcessState::New);
    EXPECT_EQ(pcb.pid, ProcessId{2});
    EXPECT_EQ(pcb.parent, ProcessId{1});
    EXPECT_EQ(pcb.program, config);
    EXPECT_EQ(pcb.arrival, 5);
    EXPECT_EQ(pcb.remaining, 12);
    EXPECT_EQ(pcb.pc, 0);
    EXPECT_EQ(pcb.cpu_time, 0);
    EXPECT_EQ(pcb.waiting_at(5), 0);
    EXPECT_FALSE(pcb.turnaround());
    EXPECT_FALSE(pcb.io_due);
    EXPECT_TRUE(pcb.transitions.empty());
}

TEST(Pcb, RejectsInvalidWorkloadsAndIdentities) {
    for (const ProcessConfig& config : std::vector<ProcessConfig>{
            {" ", 1}, {"a", 0}, {"b", -1}, {"b", 3, 0, 0, IoPlan{0, 1}},
            {"b", 3, 0, 0, IoPlan{3, 1}}, {"b", 3, 0, 0, IoPlan{2, 0}}}) {
        EXPECT_THROW(config.validate(), std::invalid_argument);
    }
    EXPECT_THROW(ProcessControlBlock(ProcessId{0}, {}, {"a", 1}, 0), std::invalid_argument);
    EXPECT_THROW(ProcessControlBlock(ProcessId{2}, ProcessId{2}, {"a", 1}, 0), std::invalid_argument);
    EXPECT_THROW(ProcessControlBlock(ProcessId{1}, {}, {"a", 1}, -1), std::invalid_argument);
}

TEST(Pcb, ChecksEveryStateCausePair) {
    using S = ProcessState;
    using C = Cause;
    const std::map<std::pair<S, C>, S> allowed{
        {{S::New, C::Admit}, S::Ready}, {{S::New, C::Reject}, S::Terminated},
        {{S::Ready, C::Dispatch}, S::Running}, {{S::Ready, C::Kill}, S::Terminated},
        {{S::Running, C::Preempt}, S::Ready}, {{S::Running, C::RequestIo}, S::Blocked},
        {{S::Running, C::Wait}, S::Blocked}, {{S::Running, C::Exit}, S::Terminated},
        {{S::Running, C::Kill}, S::Terminated}, {{S::Blocked, C::IoDone}, S::Ready},
        {{S::Blocked, C::ChildExit}, S::Ready}, {{S::Blocked, C::Kill}, S::Terminated}
    };
    for (auto state : {S::New, S::Ready, S::Running, S::Blocked, S::Terminated}) {
        for (auto cause : {C::Admit, C::Dispatch, C::Preempt, C::RequestIo, C::IoDone,
                           C::Wait, C::ChildExit, C::Exit, C::Kill, C::Reject}) {
            const auto it = allowed.find({state, cause});
            if (it == allowed.end()) {
                EXPECT_THROW((void)next_state(state, cause), std::logic_error);
            } else {
                EXPECT_EQ(next_state(state, cause), it->second);
            }
        }
    }
}

TEST(ReadyQueue, RemovesOnlySelectedPidAndPreservesFifo) {
    ReadyQueue ready;
    EXPECT_TRUE(ready.empty());
    EXPECT_FALSE(ready.dequeue());
    for (int n : {3, 2, 1}) ready.enqueue(ProcessId{n});
    EXPECT_EQ(ready.size(), 3u);
    EXPECT_TRUE(ready.contains(ProcessId{2}));
    EXPECT_TRUE(ready.remove(ProcessId{2}));
    EXPECT_FALSE(ready.remove(ProcessId{2}));
    EXPECT_EQ(ready.dequeue(), ProcessId{3});
    EXPECT_EQ(ready.dequeue(), ProcessId{1});
    EXPECT_TRUE(ready.empty());
}

TEST(ReadyQueue, GuardsMembershipAndSupportsClear) {
    ReadyQueue ready;
    EXPECT_THROW(ready.enqueue(ProcessId{0}), std::invalid_argument);
    ready.enqueue(ProcessId{1});
    EXPECT_THROW(ready.enqueue(ProcessId{1}), std::logic_error);
    EXPECT_EQ(ready.size(), 1u);
    ready.clear();
    EXPECT_FALSE(ready.contains(ProcessId{1}));
    EXPECT_TRUE(ready.empty());
}
} // namespace kernelx
