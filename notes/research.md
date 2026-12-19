# Research

## Staleness-Aware Training
During training, the baseline target is calculated as $y_t = class(mid{t+h} - ref_t)$ where $t$ is the time at which we are evaluating having processed the message. Naively, $t$ would simply be the timestamp associated with the ITCH message, however this neglects the fact that there is associated latency with parsing, computing features, and the model inference itself. We can model this as $t$ being the timestamp at which the message arives, $t + h$ being the time at which we are trying to predict signal by (the horizon), and $t + \Delta$ being the time at which the prediction is actually made. Note that the model is trained on $mid_{t + h} - ref_{t}$ which is broken into $(mid_{t + \Delta} - ref_{t}) + (mid_{t + h} - ref_{t + \Delta})$. However, all the signal in $mid_{t + \Delta} - ref_{t}$ cannot be exploited, since the prediction is not made until $t + \Delta$.

Instead, models are trained to be _staleness-aware_ meaning that the timestamp meaning that we supply $t = t + \Delta$, and provide a feature to the model indicating message queue depth. Critically, $\Delta$ is _load-dependent_, meaning that latency is determined on the fly as messages are being parsed, rather than measured offline and applied statically, in conjunction with the queue depth feature.

One limitation of using clock time, instead of event time (# of events), is that every interval now has equal importance, even though some clock time intervals are drastically more volatile than others. To account for this, we include a message rate/intensity feature.
