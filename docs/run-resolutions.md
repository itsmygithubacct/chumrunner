# Run Resolutions

Generated contracts support a required route and a separate optional
opportunity. The optional objective is never needed for success, but completing
it adds a settlement bonus and can open a fourth extraction method.

## Optional opportunities

Every generated run family supplies its own optional-objective text. Each
exterior district has one authored inspect hotspot. During a generated run in
its target district, the hotspot carries an open diamond; inspect it with the
normal Action/Enter command to bank the objective. The cue changes to a
framed tick, and the pocket terminal reports the opportunity as `SIDE DONE`.
The completion is stored in the contract's existing `completed_mask`, so
active and completed records remain canonical v17 saves.

The optional bonus is ten percent of the offered reward, with a minimum of ten
credits. It is paid only with a successful settlement. A player can still use
any standard route after banking the bonus.

## Extraction routes

Contracts with a required extraction objective keep three standard routes:

- cross an authored district link;
- step onto a directional-arrow extraction point;
- buy an available transit ride.

Those routes preserve the run's quiet, loud, or collateral outcome. Bodyguard,
courier, acquisition, and extraction runs also support a safehouse handoff.
After banking the optional objective and completing every required objective
except extraction, return to the completed hotspot and use Action/Enter. The
handoff costs 15 credits, advances the campaign clock by two hours, returns
the crew to Null Market, and records the alternate outcome.

The handoff is unavailable before the required work is done, when the crew
cannot pay, or after collateral has exposed the route. Rejections do not change
credits, time, location, objective state, or outcome.

## Settlement records

Quiet pays 110 percent of the current reward, loud pays 100 percent,
collateral pays 50 percent, and alternate pays 85 percent before the optional
bonus. The terminal's completed-work view shows the outcome, gross reward, and
whether the optional objective was completed.

## Verification

Run the native scenario replay directly:

```sh
./chumrunner --run-resolution-test
```

Run the policy, paired-process replay, and native replay together:

```sh
make test-run-resolutions
```

The release gate repeats the replay from the packaged executable and requires
`docs/run-resolutions.md` plus
`packaging/run-resolution-policy.json` inside the archive.
