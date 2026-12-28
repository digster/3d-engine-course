// engine/include/engine/core/denormals.hpp — numbers too small to be worth waiting for.
//
// Lesson 9.6. The smallest ordinary float is 1.2e-38. Below it there are 23 bits more of ever
// smaller, ever less exact ones, down to 1.4e-45: the DENORMALS. They exist so that x - y is
// zero only if x equals y, which some mathematics needs. The processor computes with them in a
// slow helper, a hundred cycles or more for one operation.
//
// No length, colour or velocity of ours means anything at 1e-39. But such numbers turn up: in a
// sound that fades, in a body that comes to rest, and in the unused half of a vector register,
// where the profiler of Lesson 9.6 found one that cost every pixel of the software renderer a
// sixth of its time. So the engine tells the processor to take them for zero.
//
// THE SETTING BELONGS TO A THREAD. `platform::start`, the job system's workers and the mixer's
// callback each make it for theirs. If you start a thread of your own that computes, call it there.
#pragma once

namespace engine {

/// From now on this thread takes a denormal operand for zero, and gives zero for a result that
/// would be one. On a processor we do not know how to tell, nothing happens.
void flush_denormals();

/// Does this thread? Asked by doing it, and not by reading the setting back.
[[nodiscard]] bool denormals_are_flushed();

} // namespace engine
