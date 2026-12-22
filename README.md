# tachyon-tick
 
tachyon-tick is a C++ NASDAQ ITCH parser, order book and feature layer.
 
## Design
 
### Order Book
 
The order book currently exists as a naive, oracle implementation. There is a validation harness set up such that more optimized books can be checked update-by-update against the oracle book, allowing for rapid iteration on more optimized designs that aren't as trivially correct.
 
### Validation
 
Confidence in the oracle book itself comes from two places. First, the implementation is incredibly simple, meaning one can have high confidence in correctness by simply reading the code. Second, two invariants are put into place and tested; these also carry over to any other book that matches the oracle update-by-update.
 
1. *Uncrossed-book Invariant:* The core invariant that must be true is the "uncrossed-book invariant", which states that the best bid price ($p_{bid}$) is always less than the best ask price ($p_{ask}$). Note that if $p_{bid} \geq p_{ask}$ then the orders should have already matched, and a trade gone through, thus the order book is "crossed" and incorrect (assuming the matching engine itself is correct, which is a safe assumption for NASDAQ data). The uncrossed invariant can safely be untrue when a symbol is undergoing an auction. In this case orders pile up on the book, and until the auction clears the order book may be crossed.
2. *Correct-matching Invariant:* We can also check the oracle through the invariant that any `E` message (a message signifying that some quantity of an order was executed) _must_ have matched at the current best price on its side. Thus, the `E` price must be equal to the best bid/ask. However, note that since auction orders are not cleared immediately on our end, if `E` messages come in during the auction clearing timeframe (while we're still receiving `C` messages), then it is possible that the best bid/ask is a _stale_ order.
 
Unfortunately, auction trades do not have a deterministic endpoint marker (i.e. we cannot know precisely when the book has been cleared of stale auction orders based on ITCH messages). Instead, we empirically measured that waiting 10 ms after receiving the symbol resumption message gives enough headroom on the available data to start enforcing the invariants again.
 
### Feature Layer
 
The feature layer takes a set of feature nodes, and its planner sorts them by dependency and builds a plan for each symbol and event type. It is designed to allow features to be _composable_, meaning that a feature can depend on other features. E.g. `MidEmaOffset` (how far the mid price is from its exponential moving average) reads from the `Mid` feature, and the planner makes sure `Mid` runs first.
 
Plans are built by building up a dependency graph of the features associated with that plan, pulling in anything they depend on, and then performing a topological sort in order to get a simple array of function pointers to iterate through and execute. If multiple features share a dependency it only gets computed once per plan, and a feature's value is only computed if something actually depends on it. These plans are constructed once, leaving only the simple iteration and execution of the function pointers in the hot path (plan execution upon event trigger). Features themselves are stored in a chained arena allocator to keep them close together in memory.
 
## Status
 
The oracle book, validators, feature layer and recorder are all working. An optimized book hasn't been built. I stopped here because the research idea I was building toward, accounting for how stale a model's prediction is by the time it's ready, had already been explored in published work.
