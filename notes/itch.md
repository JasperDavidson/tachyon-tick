# ITCH v5 Notes

## General Notes
time represented as nanoseconds since midnight
price is integer and can be interp but could also be decimal
 - I think the "implied decimal places" dictates where we place the decimal, but the number itself is an integer
 each instrument has a low integer locate code -> use vector?
 - reassigned at the beginning of each day
 - 0 if message not associated with symbol
 integer fields are BIG endian
 alpha fields are left aligned with right padding to length of field

## System event messages
 - These comm information like nasdaq opening, market opening, market closing, nasdaq closing, end of messages
 - Should primarily be useful for handling the parser's state transitions

## Stock directory messages
 - These messages provide preliminary information about a stock at the beginning of the day
    - useful e.g. for setting up your mapping of symbols to their daily ids
    - We also want to focus on 'Q' fields initially:
        - 1. These are Nasdaq based stocks, so we get more information and more displayed liquidity
        - 2. Global select (Q) is specifically where the largest and most liquid companies are
 - A lot of fields not super relevant for us I don't think? At least for the order book, maybe the model can use some
 of these as features?

## Stock trading action messages
 - Prior to SYSTEM hours a "T" message is sent out for every valid symbol, otherwise assume halted (this is part of
 the H message)
 - Implementing and understanding "Q" will also be needed

## Add order messsages
 - Contains a lot of standard information pertinent to adding a valid order to our book
 - Contains an order reference used to identify it later for updating
 - Comes in non-mpid and mpid variants -> could be useful as a feature later for detecting which firms are active but
 otherwise ident ('A' and 'F')

## Modify order messages
 - Update messages _purely_ decrement the count associated with an existing order -> once 0 gets removed from the book
    - Effects are cumulative

 - 'E' means that a trade was executed, so we are removing the traded quantity from the book

 - Can include an alternative price executed at as well ('C')
    - Both normal and w/price can be received for the same order
    - Alternative execution prices usually occur after a cross (auction)
        - This means that instead of trades continously matching with each other, they built up over time and we're all
 executed at some price
        - Note that the 'C' order contains a "printable" flag; usually a cross will be "non-printable" since it's telling
 us how to update specific orders based on how the auction went
            - These are bookkeeping messages, a 'Q' message is also sent with the overall auction result
        - If it's "printable" this means that a trade did just occur at an alternative price, outside of an auction

 - 'X' means that an order is *partially* canceled, so we are removing the specfied quantity from the book
    - Same impl as 'E' for the book, but very diff meaning for models
 - 'D' removes an order from the book entirely

 - 'U' removes the entire order and creates a new one (with a NEW reference number)
    - Seems like it can effectively be implemented by a 'D' then ('A' or 'F')
        - For the book at least, the feature layer should likely keep this semantically separate

## Trade messages
 - Cross and non-cross messages are separate
    - "Cross" meaning that an auction occured, see above

 - 'P' is the non-cross trade message; provides execution details for match events involving _non-displayable_ order types
    - Trade messages do **not** affect the order book, since they involve "non-displayable" order types
    - Still important that these are fed to the feature layer: At a base level they contain actual trades that occured, but also signal hidden liquidity

 - 'Q' is the cross trade message; provides bulk execution details for the result of an auction
    - Avoid logging non-printable 'C' messages to prevent double counting with 'Q's

 - 'B' indicates that an execution was _broken_; this effectively means the trade should not have happened and will be reversed
    - From order book pov nothing needs to happen since the relevant orders were already removed from the book when the trade occured
    - The feauture layer likely should reflect broken trades, although it's rare enough we should investigate if including them

## Net Order Imbalance Messages
 - 'I' is the "Net Order Imbalance Indicator" (NOII) message; it contains information about the parallel auction book ran before opening and closing of regular trading day, as well as halt-reopening crosses
    - These 'I' messages contain information about the current state of the opening/closing auction book -> a separate 'Q' message arrives detailing what actually occured
    - Useful as a feature to the model to predict initial liquidity, especially since these get sent in increasingly smaller intervals as the auction approaches execution
