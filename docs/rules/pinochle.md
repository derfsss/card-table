# Pinochle

Source: four-handed partnership auction Pinochle as described on pagat.com
(<https://www.pagat.com/marriage/pinmain.html>), with the options below.
Card Table's own wording.

## Players and cards

4 players in two partnerships; partners sit opposite each other. One
48-card Pinochle pack: two each of the 9, Jack, Queen, King, 10 and Ace in
each of the four suits. Within a suit the cards rank **A (high), 10, K, Q,
J, 9**. Play goes clockwise (to the left).

## Deal

The first dealer is chosen at random; the deal passes to the left after
each hand. All 48 cards are dealt three at a time, starting with the player
on the dealer's left: 12 each.

## Auction

Starting with the player on the dealer's left, each player in turn either
bids or passes. A bid is the number of points the bidder's side promises to
make from meld and tricks together. The lowest bid is **250**; each bid
must be higher than the last, in steps of 10 (jumps are allowed). A player
who passes is out of the auction for the rest of the hand. The auction ends
when three players have passed; the last bidder is the **declarer**.

If the first three players all pass, the last player (the dealer) must bid
at least 250.

## Trumps and passing

The declarer names any suit as trumps. Then the declarer's partner passes
**four cards** face down to the declarer, who adds them to their hand and
passes four cards back.

## Meld

Everyone then shows their meld, which scores for their side:

| Meld | Points |
|---|---|
| Run: A, 10, K, Q, J of trumps | 150 |
| Run with an extra King or Queen of trumps | 190 (each extra one 40) |
| Run with an extra King and Queen of trumps | 230 |
| Double run (two runs in trumps) | 1500 |
| Royal marriage: K and Q of trumps | 40 |
| Marriage: K and Q of another suit | 20 |
| Dix: the 9 of trumps (each) | 10 |
| Pinochle: Queen of Spades and Jack of Diamonds | 40 |
| Double pinochle | 300 |
| Aces around: an Ace of each suit | 100 (both of each: 1000) |
| Kings around | 80 (both of each: 800) |
| Queens around | 60 (both of each: 600) |
| Jacks around | 40 (both of each: 400) |

A card may be part of several melds of different kinds (a King of Spades in
a marriage and in Kings around, say), but not of two melds of the same
kind. Runs only count in trumps.

Only 250 points can be won in tricks. If the declaring side's meld is more
than 250 short of the bid, it is "not on the board" and loses at once (see
Scoring). The declarer may also **throw in** the hand before leading to the
first trick.

## Play

The declarer leads to the first trick; the winner of each trick leads to
the next.

- You must follow suit if you can, and must play a card that **beats** the
  card now winning the trick if you can.
- If you can't follow suit you must **trump**; if a trump has already been
  played you must beat it if you can.
- If you can do neither, play any card.
- A trick is won by the highest trump in it, or else by the highest card of
  the suit led. Of two identical cards, the one played first wins.

## Scoring

Aces, 10s and Kings won in tricks (the **counters**) are worth 10 points
each, and the last trick 10 more: 250 points in all.

- **Declaring side:** if its meld plus its trick points reach the bid, it
  scores them all. If not, it scores nothing and the bid is taken off its
  score.
- **Other side:** scores its meld plus its trick points, but only if it won
  at least one counter or the last trick ("saving the meld"). If it did
  not, it scores only its dix.
- **Throwing in, or not on the board:** the declaring side loses the bid;
  the other side scores its meld (and no trick points).

The first side to reach **1500 points** wins. If both sides pass 1500 on
the same hand, the declaring side wins.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Game | **1500**, 1000, 500 | The score a side needs to win |
| Lowest bid | **250**, 200 | The smallest opening bid |
| Passing cards | **4 each way**, 3 each way, none | Cards passed between the declarer and partner |
| Beating the winning card | **must beat it**, need not | Need not: the "newer rules" on pagat; you must still follow suit and trump |
| Extra King or Queen with a run | **40 each**, only as a pair | Only as a pair: a run with one extra King or Queen scores 150, with both 190 (a pagat variation) |
| If everyone passes | **last player must bid**, deal again | What happens when nobody bids |

## Departures from the source

- **Pass with help** (pagat's family game) is not used: a call is a bid or
  a pass.
- **The dix of a side that takes no points:** pagat scores it when the dix
  was the side's only meld; Card Table always scores the dix (and only the
  dix) of a side that failed to save its meld.
- **Nines around** and **tens around** score nothing, as in most rules.
- **Equal scores at the end** can't happen: the game ends when a side
  reaches the target, and if both do, the declaring side wins.
- **Meld on the table:** the cards each player melded are shown beside
  their hand until the end of the first trick, and everyone remembers them.

## Playing in Card Table

- **Bidding:** the prompt shows your bid. Change it with **-10**, **+10**
  and **+50**, then press **Bid**, or press **Pass**.
- **Trumps:** press one of the four suit buttons.
- **Passing:** click four cards, then press **Pass 4 cards**.
- **Throwing in:** as declarer, before your first lead, press **Throw in**.
- **Playing:** click a card; cards you may not play are greyed out.
- Bids, meld, trick points and the scores are on the name plates and in
  the sidebar (each side's score so far, then this hand's meld and trick
  points); each meld is listed in the log, laid out on the table during
  the first trick, and shown as cards in the end-of-hand box.

## Computer players

- **Beginner** misjudges its hand when bidding and often plays any card it
  may.
- **Normal** values its hand as its best meld plus the trick points it
  expects, bids up to that, names the best trumps, passes trumps and Aces
  to its partner, passes back cards that cost it no meld, throws in a
  hopeless hand, and plays to win tricks, giving counters to a partner who
  has the trick.
- **Expert** bids a little higher when its partner has bid, and tries each
  card it could play against guesses at the hidden hands (keeping what it
  has seen in the meld and the passes).
