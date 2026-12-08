## Feature layer
 - The feature layer is fed by the parser as it extracts information _and_ the order book as it maintains state. This implies that parsing an single message needs to be an atomic operation from the perspective of the feature layer
    - NOTE: A single message may not necessarily capture the full scope, i.e. a large order may contain several execution messages that sweep the price levels -> investigate this
