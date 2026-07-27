# Campaign Cadence

Chumrunner turns its persistent campaign-hour counter into a readable local
clock. A new campaign begins at 08:00 on day 1. Elapsed hours survive saves,
travel, treatment, recovery, sourcing, and contract work; the display derives
the current day, hour, and phase from that single durable value.

The four phases are fixed:

| Phase | Local hours |
| --- | --- |
| Dawn | 05:00-07:59 |
| Day | 08:00-17:59 |
| Dusk | 18:00-20:59 |
| Night | 21:00-04:59 |

World, service, supplier, and terminal views show the current day, local hour,
and phase. The clock has no real-time or environment dependency.

## Supplier schedules

Supplier availability uses half-open local-hour windows. Equal opening and
closing hours mean around-the-clock service; a closing hour earlier than its
opening hour crosses midnight.

| Supplier | Open | Close | Availability |
| --- | ---: | ---: | --- |
| Null Cooperative | 00:00 | 00:00 | Around the clock |
| Razor Counter | 00:00 | 00:00 | Around the clock |
| Signal House | 06:00 | 22:00 | Day and evening |
| Ember Exchange | 16:00 | 06:00 | Evening through dawn |
| Undertow Cache | 18:00 | 04:00 | Dusk and night |

The supplier screen shows the authored window and current hour. Access is
checked both when the catalog opens and when a purchase is confirmed, so a
supplier that closes cannot partially charge or alter inventory.

## Night pressure and transit

Ambient encounters entered at night add four credits to the normal cost of
withdrawing. The surcharge is deliberately limited to optional street
encounters: story contracts, generated contracts, and restricted-facility
combat retain their authored balance.

Transit has a 12-credit outbound base fare and an 8-credit return base fare.
Dusk adds two credits and night adds four. The services view always shows the
current quotes, and insufficient funds leave location, credits, and campaign
time unchanged.

## Deterministic acceptance

Run:

```sh
make test-campaign-cadence
./chumrunner --campaign-cadence-test
```

The native replay checks eight phase boundaries, every supplier while open,
all three bounded suppliers while closed, day-versus-night withdrawal cost,
eight phase/direction fare quotes, an actual night transit purchase, an atomic
closed-supplier rejection, and four canonical version-17 save round trips.
It runs before graphics initialization and is repeated under distinct process
markers by `packaging/campaign-cadence-policy.json`.

`make test-package` also compares this document and the cadence policy with
their archived copies, checks that the packaged executable is the gated
binary, and runs the replay directly from the archive.
