# Seven-Card Stud

Source: Seven-Card Stud as described on pagat.com
(<https://www.pagat.com/poker/variants/sevenstud.html>), with the general
poker rules there (<https://www.pagat.com/poker/rules/>) for hand ranks,
betting and side pots, and the options below. Card Table's own wording.

## Players and cards

2 to 7 players, each for themselves, with a standard 52-card pack. Every
player starts with the same number of chips (1000 by default). Chips are
whole numbers.

Poker hands rank as in Texas Hold'em (see its rules page): straight flush,
four of a kind, full house, flush, straight, three of a kind, two pair, one
pair, high card. Aces are high, and also low in A-2-3-4-5. Suits never
break ties at the showdown: equal hands share the pot.

## Deal

The deal moves one seat to the left each hand. Before the deal everyone
puts in an **ante** of 10. Each player is then dealt two cards face down
and one face up (**third street**). Later each player still in gets one
more card face up on **fourth**, **fifth** and **sixth street**, and a
last card face down on **seventh street**: seven cards in all, three down
and four up.

If there are too few cards left to give everyone still in a last card, a
single card is dealt face up in the middle instead, and every player uses
it as their seventh card.

## Play

There is a round of betting after each street, five in all.

- **Third street:** the player whose card showing is lowest must **bring
  in**: put in 20 to start the betting, or instead make a full bet of 40
  ("complete" the bet). Aces are high here, so a Two is lowest; between
  equal ranks the suit decides, Clubs lowest, then Diamonds, Hearts and
  Spades. The others then fold, call or complete (raise) in turn to the
  left. If everyone just calls the bring-in, the round ends without the
  bring-in player acting again.
- **Fourth street on:** the player with the best hand **showing** (only
  pairs, two pair, three and four of a kind count among up cards; between
  equal hands the player nearest the dealer's left) acts first, and may
  check or bet. Then each player in turn folds, checks, calls or raises.

By default the betting is **fixed limit**: on third and fourth street
every bet and raise is the **small bet** (40); from fifth street on, the
**big bet** (80). On fourth street, if any player shows a pair, the first
bet may be the big bet instead, and then the raises that round are big
too. A round has at most a bet and three raises (a bring-in doesn't
count; completing it does). A player may always go all in for less; an
all-in raise smaller than a full one does not let players who have already
acted raise again.

If everyone but one folds, that player wins the pot at once.

## Showdown

After the round on seventh street the players still in show their cards.
Each makes the best five-card hand from their seven (or their six and the
shared card). The best hand wins the pot.

**Side pots:** a player who is all in can win from each other player only
as much as they put in; the rest forms side pots for the players who put
in more. A tied pot is shared; an odd chip goes to the first winner to the
dealer's left.

## End of the game

A player with no chips left is out. The game ends when one player has all
the chips, or after a set number of hands (an option). The most chips wins;
players who went out are placed by when they went out.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Stakes | **Fixed** (ante 10, bring-in 20, bets 40 and 80), double every 10 hands, double every 5 hands | Rising stakes |
| Game length | **Until one player has all the chips**, 20 hands, 50 hands, 100 hands | When the game ends |
| Starting chips | **1000**, 2000, 500 | Everyone's chips at the start |
| Betting | No limit, pot limit, **fixed limit** | No limit: a bet is at least 40 and a raise at least the last raise, up to all your chips. Pot limit: the same, but at most the pot, counting the call |
| Pair showing on fourth street | **Big bet allowed**, small bet only | Fixed limit: whether a pair showing on fourth street allows the big bet |

## Departures from pagat.com

- **Folding** is only offered when there is something to call.
- **Showing cards:** at the showdown every player still in shows their
  cards; the order is from the dealer's left.
- **Fourth-street big bet:** once the first bet on fourth street is the
  big bet, the raises are big; after a small first bet they stay small.
- **No burn cards** are dealt, so with seven players the pack never runs
  out (49 cards); the shared-card rule is there for completeness.
- **Folded hands:** a player who folds keeps their up cards on the table,
  greyed, so everyone can still see which cards are out of play.

## Playing in Card Table

- **Your cards** are at the bottom: the ones only you see on the left
  ("Face down"), the ones everyone sees on the right ("Showing").
- **The other players** are round the table, small: their face-down cards
  first, then the cards they show.
- **The pot** is in the middle (with the shared card, if there is one).
- **On your turn** press **Bring in** or **Complete to** (third street,
  lowest card), **Fold**, **Check** or **Call**, or a bet button: in fixed
  limit **Bet** or **Raise to** the set amount (and **Big bet** on fourth
  street with a pair showing); in pot and no limit **Bet** or **Min raise**,
  **Half pot**, **Pot** and (no limit) **All in**.
- The **name plates** show each player's chips, their bet in this round,
  the dealer (D), and who has folded or is all in. The box at the top left
  shows the hand number, the stakes, the street, the pot and any side
  pots, and the last hand's result.

## Computer players

- **Beginner** plays its own cards and ignores what the others show: it
  calls with any pair, folds to big bets with nothing, and raises now and
  then on a whim.
- **Normal** starts with three of a kind, pairs (raising with Tens or
  better) and three cards to a flush or straight; later it compares its
  hand with the best hand the others show, bets when it is ahead, and calls
  with four-card flush and straight draws when the price is right.
- **Expert** works out its chance of winning by dealing out the cards it
  can't see (the others' face-down cards and the cards to come) a hundred
  or more times at random, in whole numbers, leaving out every up card it
  has seen, folded hands' included. It reads the betting: a player who
  completed or raised on third street is dealt a pair or a high card face
  down in these trials, one who bet later at least a pair. It compares its
  chance with the price of a call, sizes its bets by strength, slows down
  now and then, and bluffs now and then against one or two players.
