#pragma once

#include <iterator>

#include "vanadium/lib/concurrency/TaskGroup.h"

namespace vanadium::lib::concurrency {

template <typename Iterator, typename F>
  requires std::forward_iterator<Iterator>
void ParallelFor(Iterator begin, Iterator end, F&& f) {
  TaskGroup group;

  for (auto it = begin; it != end; it++) {
    group.Run([it, &f]() {
      f(*it);
    });
  }

  group.Wait();
}

template <std::ranges::forward_range R, typename F>
void ParallelFor(R&& range, F&& f) {
  ParallelFor(std::ranges::begin(range), std::ranges::end(range), std::forward<F>(f));
}

template <std::forward_iterator Iterator, typename F>
auto ParallelMap(Iterator begin, Iterator end, F&& f) {
  using Result = std::invoke_result_t<F&, std::iter_reference_t<Iterator>>;

  const auto size = std::ranges::distance(begin, end);

  std::vector<Result> results(size);
  TaskGroup group;

  std::size_t index = 0;

  for (auto it = begin; it != end; ++it, ++index) {
    group.Run([it, &results, &f, index]() {
      results[index] = f(*it);
    });
  }

  group.Wait();
  return results;
}

template <std::ranges::forward_range R, typename F>
auto ParallelMap(R&& range, F&& f) {
  return ParallelMap(std::ranges::begin(range), std::ranges::end(range), std::forward<F>(f));
}

}  // namespace vanadium::lib::concurrency
