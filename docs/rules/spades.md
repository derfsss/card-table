# Spades

Source: the standard four-player partnership game as described on pagat.com
(<https://www.pagat.com/auctionwhist/spades.html>), with the options below.
Card Table's own wording.

## Players and cards

4 players in two partnerships; partners sit opposite each other. A
standard 52-card deck; cards rank A (high), K, Q, J, 10 down to 2.
**Spades are always trumps.** Play goes clockwise (to the left).

## Deal

The first dealer is chosen at random; the deal passes to the left after
each hand. All 52 cards are dealt one at a time, 13 each.

## Bidding

Starting with the player on the dealer's left, each player in turn bids
once: the number of tricks they expect to win, from 1 to 13. There is no
passing and no second round; a bid need not be higher than earlier bids.
A side's **contract** is the total of its two players' bids.

- **Nil** is a bid of zero: the bidder promises to win no tricks at all.
- **Blind nil** is a nil bid made before looking at your cards. It is
  allowed only for a player whose side is losing by at least 100 points.
  After all the bids, the blind nil bidder passes two cards face down to
  their partner, who then passes two cards back.

## Play

- The player on the dealer's left leads to the first trick.
- You must follow the suit led if you can; otherwise you may play any
  card.
- A trick is won by the highest spade in it, or if it has none, by the
  highest card of the suit led. The winner leads to the next trick.
- **Breaking spades:** spades may not be led until a spade has been played
  to a trick (on another suit's lead, by someone who could not follow),
  unless the leader has nothing but spades.

## Scoring

At the end of each hand, for each side:

- **Contract made** (the side's tricks are at least its bid): 10 points
  per trick bid, plus 1 point for each extra trick. Extra tricks are
  **bags**.
- **Contract set** (fewer tricks than bid): minus 10 points per trick bid.
- **Nil:** +100 if the nil bidder wins no tricks, -100 if they win any.
  The partner's bid is scored separately. A nil bidder's tricks do not
  count towards the partner's bid, but they do count as bags (1 point
  each).
- **Blind nil:** +200 if made, -200 if not.
- **Bag penalty:** bags are counted from hand to hand. When a side has 10
  or more bags, 100 points are taken off its score and 10 bags off its
  count (the rest carry on).

Example: a side on 337 points bids 5. Taking 7 tricks scores 52 (389).
Taking 8 scores 53, but if that brings it to 10 bags it also loses 100.

The first side to reach **500 points** wins. If both reach 500 in the same
hand, the higher score wins.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Game | **500**, 250, 300, 1000 | The score a side needs to win |
| Nil bids | **allowed**, not allowed | Without nil, bids are 1 to 13 (and there is no blind nil) |
| Blind nil | **when 100 behind**, not allowed, any time | When a player may bid blind nil |
| Bag penalty | **on**, off | Off: overtricks still score 1 point each but never cost 100 |
| Leading spades | **after spades are broken**, any time | Whether spades may be led before one has been played |
| Losing score | **none**, -500, -200 | A side whose score falls to this or below loses at once |

## Departures

- **Equal scores at the end:** pagat doesn't say. If both sides pass the
  target (or the losing score) with exactly equal scores, Card Table plays
  another hand.
- **Losing score** is a pagat variation (-500); -200 is a common house rule.
  If both sides fall below it in the same hand, the higher score wins.
- **Both partners nil:** pagat's basic rules don't cover it (it lists
  "double nil" as a variation). Card Table allows it and scores each nil
  separately, as above. Only one player per side may bid blind nil in a
  hand.
- **Blind nil swap:** pagat says the partner "gives back two cards"; Card
  Table lets the partner give back any two cards, including ones just
  received.
- **Blind nil decision:** a player offered blind nil sees a choice (Blind
  nil, or Look at my cards) when it is their turn to bid; until then their
  cards stay face down.
- **Bidding zero without nil:** with nil bids not allowed, the lowest bid is 1.

## Playing in Card Table

- **Bidding:** press one of the bid buttons (**Nil** and 1 to 13). When blind
  nil is allowed, press **Blind nil** or **Look at my cards** before your
  cards are shown.
- **Blind nil swap:** click two cards, then press **Pass 2 cards**.
- **Playing:** click a card. Cards you may not play are greyed out; spades
  can't be led until they are broken (unless the option allows it).
- Bids, tricks won, bags and the scores are on the name plates and in the
  sidebar.

## Computer players

- **Beginner** bids and plays by simple rules of thumb.
- **Normal** counts its sure tricks to bid, then plays to make its side's
  contract, set the opponents, avoid bags, protect a partner's nil and break
  an opponent's nil.
- **Expert** also tries bids one either side of its count (and nil), and
  tries each card it could play against guesses at the hidden hands.
