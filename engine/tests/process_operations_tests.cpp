#include "process/ProcessManager.hpp"
#include <gtest/gtest.h>
#include <limits>

namespace kernelx {
namespace {
using State = ProcessState;

TEST(ProcessCalls, ForkInheritsContextWithoutCopyingUsageOrIdentity) {
    ProcessManager os;
    const auto parent = os.create({"parent", 6, 4, 1024});
    os.pause_at(2);
    os.run();
    const auto child = os.fork(parent);
    EXPECT_NE(child, parent);
    EXPECT_EQ(os.get(child).parent, parent);
    EXPECT_EQ(os.get(child).state, State::New);
    EXPECT_EQ(os.get(child).program, os.get(parent).program);
    EXPECT_EQ(os.get(child).pc, 2);
    EXPECT_EQ(os.get(child).remaining, 4);
    EXPECT_EQ(os.get(child).cpu_time, 0);
    EXPECT_EQ(os.get(child).arrival, 2);
    os.run();
    EXPECT_EQ(os.get(child).completion, 10);
    EXPECT_EQ(os.get(child).cpu_time, 4);
    EXPECT_EQ(os.get(parent).cpu_time, 6);
}

TEST(ProcessCalls, ForkAfterIoDoesNotRepeatCompletedRequest) {
    ProcessManager os;
    auto parent = os.create({"a", 5, 0, 0, IoPlan{1, 2}});
    os.pause_at(4);
    os.run();
    auto child = os.fork(parent);
    EXPECT_TRUE(os.get(child).planned_io_issued);
    os.run();
    EXPECT_EQ(os.get(child).completion, 10);
    EXPECT_EQ(os.get(child).cpu_time, 3);
    EXPECT_EQ(os.get(child).transitions.size(), 3u);
}

TEST(ProcessCalls, ExecResetsImageAndPreservesOwnerAndLifetimeCpu) {
    ProcessManager os(3);
    const auto parent = os.create({"long", 100});
    os.pause_at(3);
    os.run();
    os.exec(parent, {"short", 2, 8, 8192});
    const auto& pcb = os.get(parent);
    EXPECT_EQ(pcb.pid, parent);
    EXPECT_EQ(pcb.program.name, "short");
    EXPECT_EQ(pcb.program.memory_bytes, 8192u);
    EXPECT_EQ(pcb.pc, 0);
    EXPECT_EQ(pcb.remaining, 2);
    EXPECT_EQ(pcb.cpu_time, 3);
    EXPECT_EQ(os.cpu().running(), parent);
    os.run();
    EXPECT_EQ(os.kernel().now(), 5);
    EXPECT_EQ(pcb.cpu_time, 5);
    EXPECT_EQ(pcb.pc, 2);
    EXPECT_EQ(pcb.first_dispatch, 0);
    EXPECT_EQ(pcb.last_dispatch, 0);
    EXPECT_EQ(pcb.transitions.size(), 3u);
}

TEST(ProcessCalls, InvalidExecLeavesOldImageAndDeadlineIntact) {
    ProcessManager os;
    const auto pid = os.create({"old", 4});
    os.pause_at(1);
    os.run();
    EXPECT_THROW(os.exec(pid, {"", 1}), std::invalid_argument);
    EXPECT_THROW(os.exec(pid, {"huge", std::numeric_limits<Tick>::max()}), std::overflow_error);
    EXPECT_EQ(os.get(pid).program.name, "old");
    os.run();
    EXPECT_EQ(os.get(pid).completion, 4);
}

TEST(ProcessCalls, ParentSleepsUntilSelectedChildExits) {
    ProcessManager os(1);
    const auto parent = os.create({"parent", 8});
    os.pause_at(2);
    os.run();
    const auto other = os.fork(parent);
    const auto child = os.fork(parent);
    os.wait(parent, child);
    EXPECT_EQ(os.get(parent).state, State::Blocked);
    EXPECT_EQ(os.get(parent).waiting_for, child);
    EXPECT_FALSE(os.get(parent).io_due);
    os.terminate(other);
    EXPECT_EQ(os.get(parent).state, State::Blocked);
    os.pause_at(4);
    os.run();
    ASSERT_EQ(os.cpu().running(), child);
    os.exec(child, {"helper", 7});
    EXPECT_EQ(os.get(child).parent, parent);
    os.exit(child);
    EXPECT_EQ(os.get(child).completion, 4);
    EXPECT_EQ(os.get(parent).state, State::Ready);
    EXPECT_FALSE(os.get(parent).waiting_for);
    EXPECT_EQ(os.get(parent).transitions.back().cause, Cause::ChildExit);
    os.run();
    EXPECT_EQ(os.get(parent).last_dispatch, 5);
    EXPECT_EQ(os.get(parent).completion, 11);
    EXPECT_EQ(os.get(parent).cpu_time, 8);
}

TEST(ProcessCalls, WaitForExitedChildReturnsImmediately) {
    ProcessManager os;
    const auto parent = os.create({"a", 5});
    os.pause_at(2);
    os.run();
    const auto child = os.fork(parent);
    os.terminate(child);
    os.wait(parent, child);
    EXPECT_EQ(os.cpu().running(), parent);
    EXPECT_FALSE(os.get(parent).waiting_for);
    os.run();
    EXPECT_EQ(os.kernel().now(), 5);
}

TEST(ProcessCalls, KilledParentCannotBeWokenByOrphan) {
    ProcessManager os;
    const auto parent = os.create({"p", 4});
    os.pause_at(1);
    os.run();
    const auto child = os.fork(parent);
    os.wait(parent, child);
    os.terminate(parent);
    os.run();
    EXPECT_EQ(os.get(parent).completion, 1);
    EXPECT_EQ(os.get(parent).state, State::Terminated);
    EXPECT_EQ(os.get(child).parent, parent);
    EXPECT_EQ(os.get(child).completion, 4);
    EXPECT_TRUE(os.ready().empty());
}

TEST(ProcessCalls, RequireRunningCallerAndDirectChild) {
    ProcessManager os;
    const auto p = os.create({"a", 6});
    const auto q = os.create({"b", 3});
    EXPECT_THROW(os.fork(p), std::logic_error);
    os.pause_at(1);
    os.run();
    EXPECT_THROW(os.exec(q, {"c", 3}), std::logic_error);
    EXPECT_THROW(os.exit(q), std::logic_error);
    EXPECT_THROW(os.wait(q, p), std::logic_error);
    EXPECT_THROW(os.wait(p, q), std::invalid_argument);
    EXPECT_THROW(os.wait(p, p), std::invalid_argument);
    EXPECT_THROW(os.wait(p, ProcessId{100}), std::out_of_range);
    EXPECT_EQ(os.cpu().running(), p);
    EXPECT_EQ(os.table().size(), 2u);
    os.run();
    EXPECT_EQ(os.kernel().now(), 9);
}
} // namespace
} // namespace kernelx
