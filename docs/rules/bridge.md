# Contract Bridge

Source: Contract Bridge as described on pagat.com
(<https://www.pagat.com/auctionwhist/bridge.html>), with rubber scoring and
Chicago as an option. Card Table's own wording.

## Players and cards

4 players in two partnerships; partners sit opposite each other. A
standard 52-card deck; cards rank A (high), K, Q, J, 10 down to 2. Play
goes clockwise (to the left).

## Deal

The first dealer is chosen at random; the deal passes to the left after
each hand. All 52 cards are dealt one at a time, 13 each.

## Auction

The dealer calls first, then each player in turn to the left. A call is:

- a **bid**: a number of tricks over six (1 to 7) and a **strain**: Clubs,
  Diamonds, Hearts, Spades or No Trumps, ranked in that order upwards. Each
  bid must be higher than the last: a higher number, or the same number in
  a higher strain;
- **Pass**;
- **Double**: only of the last bid, made by the other side, and not yet
  doubled;
- **Redouble**: only of the other side's double of your side's last bid.

A new bid cancels any double or redouble. The auction ends when a bid is
followed by three passes; the last bid is the **contract**, and any double
or redouble stays with it. If all four players pass at the start, the
cards are thrown in and the next dealer deals.

The **declarer** is the player of the side that won the contract who first
named its strain. The declarer's partner is the **dummy**.

## Play

The player on the declarer's left leads to the first trick. After that
opening lead the dummy lays all their cards face up on the table, and the
declarer plays them as well as their own, each in its turn. The dummy
takes no part.

You must follow suit if you can; otherwise you may play any card. A trick
is won by the highest trump in it, or else by the highest card of the suit
led (in No Trumps, always the highest card of the suit led). The winner
leads to the next trick.

The declaring side must win at least six tricks plus the number bid.

## Scoring (rubber bridge)

A side that has won a game in the current rubber is **vulnerable**.

**Contract made:** points for each trick bid, **below the line**:

| Strain | Each trick |
|---|---|
| Clubs, Diamonds | 20 |
| Hearts, Spades | 30 |
| No Trumps | 40 for the first, 30 for each after |

doubled: twice as much; redoubled: four times. **Above the line:**

| | Not vulnerable | Vulnerable |
|---|---|---|
| Each overtrick, undoubled | trick value | trick value |
| Each overtrick, doubled | 100 | 200 |
| Each overtrick, redoubled | 200 | 400 |
| Making a doubled contract | 50 | 50 |
| Making a redoubled contract | 100 | 100 |
| Small slam (6 bid and made) | 500 | 750 |
| Grand slam (7 bid and made) | 1000 | 1500 |

**Contract defeated:** the defenders score, above the line, for each
undertrick:

| | Not vulnerable | Vulnerable |
|---|---|---|
| Undoubled, each | 50 | 100 |
| Doubled: first | 100 | 200 |
| Doubled: second and third, each | 200 | 300 |
| Doubled: fourth and after, each | 300 | 300 |

Redoubled undertricks are twice the doubled ones.

**Honours** (scored above the line by whichever side holds them, even the
defenders): four of the five top trumps (A, K, Q, J, 10) in one hand 100,
all five 150; in No Trumps, all four Aces in one hand 150.

**Games and the rubber:** when a side's points below the line reach 100,
it wins a game, and a new game starts (both sides' part-scores below the
line no longer count towards it). The first side to win two games wins the
rubber and scores 700 if the other side has no game, 500 if it has one.

At the end the side with more points in all (above and below the line)
wins.

## Chicago (option)

Rounds of four deals, with set vulnerability: deal 1 nobody, deals 2 and 3
the dealer's side, deal 4 both sides. If all four pass, the same dealer
deals again. Contracts score as above, with no rubber: when a side's points
below the line reach 100 in the round it scores a game bonus at once (300
not vulnerable, 500 vulnerable) and the part-scores start again. A
part-score made on deal 4 that doesn't complete a game scores 100. Part-scores
lapse at the end of each round.

## Options (chosen before the game)

| Option | Choices (default first) | Effect |
|---|---|---|
| Scoring | **Rubber**, Chicago | As above |
| Length | **1**, 2, 3 | How many rubbers, or Chicago rounds of four deals |
| Honours | **count**, don't count | Whether honours score |

## Departures from the source

- **A drawn game** (equal totals at the end) is shown as a draw; the side
  that won the last rubber or round is listed first.
- **Claims and concessions** are not used: every trick is played out.
- **No "unfinished rubber" scoring:** the game always ends at the end of a
  rubber or round.
- **Penalties for irregularities** (bids out of turn, revokes, leads from
  the wrong hand) are not needed: the program refuses illegal calls and
  cards.

## Playing in Card Table

- **Bidding:** the buttons show the bids at one level, for example
  "2 Clubs ... 2 NT". Change the level with **Level -** and **Level +**,
  then click a strain. **Pass**, and **Double** or **Redouble** when they
  are allowed, are on the same row. The auction is in the sidebar, a line
  for each player from the dealer ("Hugo: 1D, 3NT"), and in the log; each
  player's last call is on their name plate.
- **Playing:** click a card; cards you may not play are greyed out. When
  you are the declarer, the dummy's cards are face up across the table:
  on the dummy's turn, click one of them.
- **When you are the dummy,** your partner (a computer player) plays both
  hands; you watch.
- The contract, tricks won, vulnerability and the score are in the
  sidebar and on the name plates.

## Computer players

The computer players bid with a simple natural system:

- **Points:** high card points (Ace 4, King 3, Queen 2, Jack 1), plus one
  for each card over four in a suit.
- **Openings:** with 12 or more points: 1 No Trump with 15-17 and a
  balanced hand (no singleton or void, at most one doubleton); 2 No Trumps
  with 20-21 balanced; otherwise one of a five-card major (Spades if the
  majors are equal), or else of the longer minor (Diamonds with 4-4,
  Clubs with 3-3). With 5-10 points: a weak two in a six-card Diamond,
  Heart or Spade suit, or a three-level opening with seven cards.
- **Competing:** an overcall shows a five-card suit and 8-16 points (10 at
  the two level); 1 No Trump over an opening shows 15-18 balanced; a double
  of a one- or two-level opening with 12+ points and two or fewer cards in
  the suit opened is for takeout, and partner names their longest suit.
- **Responses and later bids:** each player adds their own points to what
  their partner has shown and looks for an eight-card fit (a major first).
  With 25 or more together they bid game (3 No Trumps, 4 of a major, 5 of
  a minor with 28 or more), with 33 a small slam and 37 a grand slam;
  with less they stop in a part-score. Without a known fit they show a new
  four-card suit or bid No Trumps. With 6 or more points facing an opening
  bid they don't pass. A raise of partner's suit shows three-card support
  for a major (four for a minor).
- **Doubles for penalty:** of a contract of three or more when the side
  has 23 or more points and the doubler holds four trumps (or the contract
  is at the four level or higher).

Card play:

- **Beginner** misjudges its points by up to two when bidding, sometimes
  passes when it should bid, and often plays any card it may.
- **Normal** bids by the system and plays to win tricks: leads winners and
  long suits, plays second hand low, wins cheaply, trumps when void and
  leaves tricks its partner has won.
- **Expert** bids as the Normal player does, and in the play tries each
  card it could play against a few guesses at the hidden hands (keeping
  every known void).
