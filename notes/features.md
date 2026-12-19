# Features
Features can broadly be broken down into two categories: **snapshot** features, which represent the state of the system at any point in time, and **flow** features which describe how the system is changing over time. Listed below is an initial feature set I believe is well-suited for this financial problem.

This doc is just for broad thoughts on features overall, the model specific doc details more what it will use and how.

## Snapshot features
- The weighted mid price: This takes into account (and is highly collinear with) the imbalance present in the system. This is useful for the model to understand how much pressure by the market currently, which helps predict direction.
    - Consider performing tests with using stoikov microprice as well in the future
    - This represents an offset from the mid price
- The bid/ask spread: This provides an indicator of how willing the market is to trade currently, and can signal uncertainty as orders are placed deeper in the book; liquidity providers pull back
    - Hypothesis: The spread's effect is nonlinear in its size
- Time: One of the most consequential features as the timestamps establishes causal dependency across events. Mostly useful for flow, but the raw time of messages is very important as across days similar patterns of trading action can be found across different time buckets
- Deeper level imbalance: Capturing the imbalance between the best bid/ask is important as it signals where the market is going most immediately, but at longer horizons or in moments of volatility understanding the deeper structure of the order book is important to understanding how the book will evolve over time, and thus predicting the direction of the price.
- Level quantities: Having some measure of the level quantities is important, as imbalance throws away scale and price impact scales with depth as well

## Flow features
- Order Flow Imbalance: While primarily used in the original paper to _explain_ price movement, I think there is some potential for it to be a sort of "momentum" indicator for the price, as studies have shown that order flow is persistent
- Event Rate: How quickly are events (adds, cancels, etc.) coming into the book at a moment in time? Where in the book are they happening? Hypothesis: Useful as a proxy for volatility, and can also signal asymmetric information.
    - Separate this into cancel rate, order rate, trade rate, etc.
    - This likely is collinear with the raw time features, rendering them not needed -> perform an ablation
- Order and trade counters: The hypothesis here is that order/trade ratio is important as it helps represent how large players in the market are repositioning their quotes, signaling they have found information regarding price movement
    - This is likely encoded by the rates above already -> perform an ablation
- Recent mid change: Encapsulates how the mid price of the stock has changed recently. Use an exponential moving average with time decay in order to give more information weight to more recent prices. past != future returns necessarily, but in combination with other features can be informative
    - Specifically use $p_{mid} - ema(mid)$ in order to gain insight into how "off" the price is from what it was prior
- Volatility: 
    - Big vs small tick is a book state, not a per-symbol label: decide it from the current spread in ticks (e.g. NVDA sits near 1 tick in some sessions and 2+ ticks in others)
    - In big tick states, mid move magnitudes are approximately constant (≈ one half-tick), so up/down semivariance reduces to a count and becomes a linear combination of realized volatility and return
    - In small tick states, mid move magnitudes can have much more variance, so measuring the up/down semivariance in addition to or instead of them can be quite valuable
    - Flicker (a multi-tick jump that snaps back) adds to both up and down semivariance and inflates realized volatility, but cancels in their difference (signed jump variation), so the difference keeps directional information that flicker doesn't drown out
- Time since last book update: Provides a signal on how stale the past state was which could inform when the next move will happen (per type of event at the best quotes)
