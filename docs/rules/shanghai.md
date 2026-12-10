# Shanghai Rummy

Source: Shanghai Rummy as described on pagat.com, in its Contract Rummy
page (<https://www.pagat.com/rummy/ctrummy.html>), with the options below.
Where the Shanghai section is silent, Contract Rummy's rules on that page
apply. Card Table's own wording.

## Players and cards

3 to 8 players, each for themselves. Up to 5 players use two 52-card packs
and four jokers (108 cards); 6 to 8 players use three packs and six jokers.

**Penalty values** (for cards left in your hand): joker 50; ace 20; 8 to
king 10; 2 to 7 five.

## Aim

A game is seven deals. In each deal you must first lay down that deal's
**contract**, then get rid of the rest of your cards. When someone goes out
the others score penalty points for the cards they still hold. After the
seventh deal the lowest total wins.

## Melds

- A **set**: three or more cards of the same rank, in any suits (with two
  packs, identical cards are allowed).
- A **run**: four or more cards of one suit in sequence. Aces are high only:
  J-Q-K-A is a run, A-2-3-4 is not, and nothing goes round the corner.
- **Jokers** are wild, but a meld may hold **one joker at most**. A joker
  stands for one card that never changes.

## The deal and the contracts

The first dealer is chosen at random; the deal passes to the left. Each
player gets **11 cards**; the next card is turned up to start the discard
pile and the rest is the stock. The player left of the dealer starts.

| Deal | Contract |
|---|---|
| 1 | two sets |
| 2 | one set and one run |
| 3 | two runs |
| 4 | three sets |
| 5 | two sets and one run |
| 6 | two runs and one set |
| 7 | three runs, every card, no discard |

## A turn

1. **Draw** the top card of the stock, or take the top card of the discard
   pile.
2. **Go down**: lay down the whole contract at once (or nothing). Two sets
   in it may not be of the same rank, and two runs of one suit may not join
   up into one (5-8 and 9-Q of hearts); runs with a gap between them, or
   that overlap, are fine. Melds may be longer than the minimum.
3. Once down (this turn or later): **add cards** to anyone's melds: a set
   takes any card of its rank, a run grows at either end. A joker may be
   added to a meld that has none.
4. **Discard** one card.

There are no further melds of your own after the contract.

## Buying

When the player whose turn it is draws from the stock, the top discard may
be **bought** by any other player (but not by the player who threw it). The
buyer takes it and also the **top two cards** of the stock, but may not lay
down or discard until their own turn; then the player whose turn it is
draws. When several players want it, the one whose turn comes soonest gets
it. Each player may buy at most **twice** in a deal. Taking the discard in
turn is free and stops anyone buying it.

## Going out and scoring

The deal ends when a player has no cards left: by discarding the last card,
or by laying down or adding it. In the seventh deal you must lay down every
card in your hand at once (runs may be longer than four), and play ends at
once with no discard. Every other player adds the value of the cards in
their hand to their penalty total.

**The stock running out:** the discard pile, except its top card, is
shuffled to make a new stock.

## Options (chosen before the game)

Every option can be changed on the game's set-up screen. **Reset to
standard rules** puts them all back to the defaults below.

| Option | Choices (default first) | Effect |
|---|---|---|
| Aces in runs | **high only**, high or low | Contract Rummy lets the ace be low (A-2-3-4) too, never both |
| Cards with a buy | **two**, one | Contract Rummy's buyer takes one penalty card |
| Buys per deal | **two**, three | How often each player may buy in a deal |
| The last deal | **meld every card**, like the others | Like the others: go down, then add and discard as usual |
| Penalty values | **Shanghai (5/10/20/50)**, Contract Rummy | Contract Rummy: 2-10 face value, pictures 10, aces and jokers 15 |

## Departures from pagat.com

- **"Shanghai" calls** (claiming a discard that fits a meld on the table,
  or blocking that by announcing it) are not played.
- **Moving a joker:** the Shanghai section says nothing; Contract Rummy's
  exchange of a run's joker for the real card is not played here.
- **The stock running out:** pagat ends the deal only when the stock and the
  discard pile are both used up, which can take for ever in the last deal.
  Here the stock is rebuilt from the discards twice at most; the next time it
  runs out the deal ends and the hands are scored as they stand.
- **6 to 8 players** use three packs and six jokers (pagat names no player
  count for Shanghai).
- **Buying order:** the players who may buy are asked one at a time,
  starting from the player after the one drawing.
- **Jokers' places** are chosen for you when you go down from the screen;
  computer players and saves may state any valid place.

## Playing in Card Table

- **Drawing:** click the stock, or the discard pile to take its top card.
- **Buying:** when another player draws from the stock, you are asked
  whether to buy the discard: press **Buy it** (or click the pile) or
  **No thanks**.
- **Going down:** press **Go down** with nothing selected and the table lays
  down the contract for you, choosing the melds that get rid of the most
  points. Or select exactly the cards you want to use and press Go down.
- **Adding to a meld:** select one card and click the meld.
- **Discarding:** select one card and press **Discard**, or click the pile.

## Computer players

- **Beginner** goes down when it can, throws a random card now and then,
  sometimes forgets to add cards to the melds and rarely buys.
- **Normal** measures how many cards it still needs for the contract,
  keeps the cards that bring it closer, takes and buys discards that help
  (keeping a buy in hand for later), and throws its costliest useless cards.
- **Expert** also looks one card ahead: among equally good discards it keeps
  the hand that the most unseen cards would improve. It buys every discard
  that helps, dumps high cards when someone who is down is close to going
  out, and avoids throwing what the next player collects or what fits a
  meld on the table.
