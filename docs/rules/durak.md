# Durak

Durak means "fool". Source: Podkidnoy (throw-in) Durak as described on
pagat.com (<https://www.pagat.com/beating/podkidnoy_durak.html>), with
Perevodnoy (passing-on) Durak
(<https://www.pagat.com/beating/perevodnoy_durak.html>) as an option. Card
Table's own wording.

## Players and cards

2 to 6 players, each for themselves, with a 36-card pack: the Sixes up to
the Aces of each suit. In each suit the cards rank, from high to low:

**A K Q J 10 9 8 7 6**

There is no winner, only a loser: the last player left holding cards is the
**durak**, the fool.

## Deal

The dealer deals six cards to each player, one at a time to the left. The
next card is turned face up: its suit is **trumps**. The rest of the pack,
the stock, is put face down on top of it, so the trump card is the last card
drawn. With six players there is no stock: the dealer's last card is shown
for trumps and stays in their hand.

The first deal is dealt by the last seat; after that the fool of the last
deal deals.

## Play

Play goes in **bouts**. In each bout one player attacks the player on their
left, the defender.

- **Attacking:** the attacker leads any card face up.
- **Beating:** the defender beats a card with a higher card of the same suit,
  or with any trump if the card isn't a trump. A trump can only be beaten by
  a higher trump. The beating card is laid on the card it beats.
- **Throwing in:** once every card on the table is beaten, the attackers may
  add more cards, of any rank already on the table (attacking or beating
  cards). The main attacker has the first say, then the other players round
  to the left from the defender. Each new card must be beaten too.
- **Limit:** a bout holds at most six attacking cards, and never more than
  the defender held at the start of the bout.
- **Beaten off:** when every card is beaten and nobody can or will add
  another, all the cards go to the discards and the defender attacks next.
- **Taking:** the defender may instead take the cards at any time (they must
  if they can't beat a card). The attackers may first give them more cards
  of ranks on the table, up to the limit; then the defender picks up every
  card on the table. The defender loses their turn to attack: the player on
  their left attacks next.

After each bout everyone draws back up to six cards from the stock: the main
attacker first, then the others round to the left, the defender last. When
the stock runs out play goes on without drawing; a player whose hand is
empty then is safe and drops out. The deal ends at the end of a bout when at
most one player has cards: that player is the fool. If nobody has cards left,
the deal is a draw.

In the first deal the player with the lowest trump attacks first (the
attack itself may be any card). In later deals the player left of the dealer
attacks first.

## Scoring

The standard game is one deal: the fool loses, everyone else wins. Over
several deals, whoever was the fool the fewest times wins; ties go by the
order of going out in the last deal.

## Options

| Option | Choices (default first) | Effect |
|---|---|---|
| Game | **Podkidnoy (throw-in)**, Perevodnoy (passing on) | Passing on: before beating any card, the defender may add a card of the same rank as the attack, which passes the whole attack to the next player, who now defends against all of it. Only allowed if that player holds at least as many cards as the attack will have |
| Who throws in | **everyone but the defender**, the defender's two neighbours | pagat: with five or six players it is usual that only the neighbours attack |
| First attack | **six**, five | The most cards in the first bout of each deal (a pagat variation) |
| Game length | **1 deal**, 3 deals, 5 deals | |

## Departures from pagat.com

- **One card at a time:** each attacker adds one card per move (they may add
  several in turn); the defender beats one card per move.
- **Order of throwing in:** pagat says the others join with the main
  attacker's permission; Card Table simply asks the main attacker first and
  then each other player in turn, and a player with nothing to add is passed
  over.
- **The trump-six exchange** and team play (four or six players in
  partnerships) are not included.
- **Several deals:** pagat counts only losses; Card Table's game length
  option counts the times each player was the fool.
- **Lowest trump:** if nobody holds a trump in the first deal, the player
  left of the dealer attacks.

## Playing in Card Table

- **Attacking or throwing in:** click a card to play it (playable cards are
  bright). Press **Done** when you don't want to add more.
- **Defending:** click a card in your hand, then the card on the table it
  beats (if it can only go one place, it goes at once). Press **Take** to
  pick up the cards. In Perevodnoy, choose a card of the attack's rank and
  press **Pass it on**.
- The trump card lies next to the stock; the sidebar shows trumps, the stock
  and who is attacking whom.

## Computer players

- **Beginner** plays any legal card, sometimes takes when it needn't, and
  throws in at random.
- **Normal** leads its lowest cards (keeping trumps), throws in low cards,
  beats each card with the cheapest card that will do, and takes early on
  rather than spend a high trump on a small attack.
- **Expert** tries each move against the same guesses at the hidden cards
  (keeping the cards it knows: those picked up from the table and the trump
  card drawn), plays the deal out with Normal players, and picks the move
  that most often keeps it from being the fool.
