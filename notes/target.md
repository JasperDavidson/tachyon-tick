## Target
- What is a target?  A target is what machine learning models learn to predict; during training we grade the model against the ground truth target (supervised learning)

An effective target is something that satisfies the following:
1. It is not clearly available from the data itself, e.g. the percentage change calc in DeepLOB which involves an $m_{-}$ term means that part of the target is already available to the model)
2. Predicting this target should serve our underling goal
3. The target should behave similarly across days and market conditions
4. The target should not be dominated by flicker, else the model may learn to predict noise
5. Given a horizon $h$, signal must exist for this target across $h$
6. Given a horizon $h$ and latency $\Delta$, signal must exist between $[\Delta, H]$

The goal we want to achieve through training is to accurately predict the direction a given symbol will move across some time horizon. To start, we can likely use a simple ${1, 0, -1}$ strategy where the model predicts if the stock will move up (1), stay flat (0), or move down (-1). Specifically, $y_t = class(mid_{t + h} - ref_t)$

During training, the true target $ref_t$ should be based on either $mid_t$ or $p_{micro}$ depending on the latency of the model. $mid_t$ yields a non-martingale time series, meaning that the model will be able to learn imbalance (a mechanical book property) as a feature; this is desirable as, while it's alpha decays rapidly, imbalance is a feature that contains signal. On the opposite side, $p_micro$ yields a martingale time series that prices in the current static state of the book, which is ideal for models with longer latencies in order to avoid training on order book signals that will decay before latency is up.
- Note, however, that using staleness-aware training we can simply use $ref_t = mid_t$ for all models. Staleness-aware training will cut out the alpha decay once it becomes a decayed signal, and is even more effective since it acts as a continuous time slider rather than us needing to determine a strict cutoff.

Should we use a smoothed mid future from $[mid_t, mid_{t + h}]$ or a single point $mid_{t + h}$? If it was a martingale, we should use the single point rather than a smoothed future as from that single point it is more likely to maintain, and the movement was not likely a flicker. Conversely, if it's not a martingale, we should use future smoothing to avoid errors due to flickering for similar inverse reasoning to the prior. Given that we are using $mid_t$, which is non-martingale, we must use a smoothed future. To do this, two approaches seem convincing:
1. If we are using a smoothed future, we should use an end window, on $[t + h - w, t + h]$ such that we capture the price change most relevant.
2. We could also use the microprice, since it takes into account the volume across the best bid/ask levels in order to produce a more accurate mid (e.g. biasing towards price increase when best price level has low quantity). Attractive here is the fact that the microprice contains a bit of predictive ability as a byproduct of using the queue levels as a factor.
We will compare both strategies to see which gives a higher out-of-sample markout.

- One final thing to note is that latency $\Delta$ may spike up past $h$ at some point, at which point we need to mark there as being no possible edge

Initial target parameters:
- Horizon: Log scale starting at $10 mus$ up to $10 ms$
- Window: w size will be 10% of h
- Threshold: Initially the smallest possible change, $\frac{1}{2}$ tick. In the future, should do investigation into varying threshold sizes and seeing which gives best markout.
    - Note that reversions specifically within the measured window are much rarer than reversions in general. As such, flickering is not a large concern for now
