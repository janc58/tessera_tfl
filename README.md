# TfL arrivals

> Live from Transport for London. No account or key needed.

The next six buses, trams or trains at a London stop on your Tessera screen, counted down like the signs at the stop:
the route, where it goes, and the minutes until it comes ("Due" under a minute).

## The tile

**Next arrivals.** On a single cell: the next arrival's route and destination at the top, the minutes big, and the two
after it underneath. Two columns or more: a row per arrival, up to six (as many as the tile is tall enough for), with
the stop's name and letter underneath.

| Option | What it does |
|---|---|
| Stop (ATCO code) | The stop's ATCO / NaPTAN code, such as `490010689OJ`. Below: where to find it. |
| Route | Only one route, picked from the routes that call at the stop now. Empty shows every route. |
| Walk to the stop | Minutes. Arrivals you can no longer make are left off. |

## Set up

1. Add this plugin to a screen in Tessera. It asks for nothing: TfL's arrivals need no key.
2. Put a *Next arrivals* tile on a page and type the stop's ATCO code into it.
3. Optionally pick a route: the list fills with the routes due at that stop.

### Finding a stop's ATCO code

- **On TfL's website**: look up the stop on tfl.gov.uk (Bus, Stop search). The address of the stop's page ends in its
  code: `.../bus/stop/490010689OJ/...`.
- **From TfL's API**: `https://api.tfl.gov.uk/StopPoint/Search/<name>?modes=bus` lists stop *groups* (`490G...`);
  `https://api.tfl.gov.uk/StopPoint/<group id>` lists the stops in a group, each with its `naptanId` (the code) and its
  `stopLetter`, the letter on the stop's flag.
- Bus stop codes start with `490`. Tube, DLR, Overground and Elizabeth line stations have codes such as `940GZZLUOXC`
  (Oxford Circus Underground) and work too.

## Privacy

Once a minute, while a tile shows it, the Tessera app in your Home Assistant asks Transport for London
(`api.tfl.gov.uk`) for the stop's arrivals. It sends only the stop's code, without a key or anything about your home,
your screens or Home Assistant. The screen itself never talks to the internet.

## Good to know

- TfL lists arrivals for roughly the next half hour; a quiet stop late at night says "Nothing due".
- The route list only offers routes with an arrival due when you open it: outside a route's hours, come back later to
  pick it.
