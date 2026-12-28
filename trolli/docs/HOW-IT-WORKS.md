# How Trolli Slicer works, in plain words

For telling family and friends what this is, what was changed and why. The full list of features is in the [README](../../README.md), every detail of every version in the [changelog](../../CHANGELOG.md).

## What it is, and why it exists

A 3D printer cannot read a 3D model. It only follows simple orders, such as "go there and push out this much plastic". A **slicer** is the program that turns the model into those orders. It cuts the model into thin layers and plans every line in them. The list of orders is called **G-code**.

Trolli Slicer is a changed copy, a **fork**, of Snapmaker Orca 2.4.3, the slicer that Snapmaker offers for its printers. It is made for the Snapmaker U1, a printer with four **toolheads**: four separate print heads, each with its own colour.

It began with everyday wishes: no login and cloud pages, one click that saves every plate of a big project as its own file, and sending files straight to the printer at home. Then came the colour gradients. In the original they never reached the pure colours at the ends, always ran straight up from the bed, and showed only one mixed colour on the screen before slicing.

## How a gradient is printed

The printer cannot stir two colours together. It uses a trick, a bit like the tiny dots in a printed magazine.

A normal layer is 0.2 mm high. Where two colours should mix, we print the wall of that layer in **two thinner passes on top of each other**, one in each colour. If blue is 0.15 mm high and yellow 0.05 mm, you see mostly blue. A little higher up the model, blue gets thinner and yellow gets thicker. The stripes are so fine that the eye mixes them.

A pass can be between 0.04 and 0.16 mm high. So one 0.2 mm layer can only show mixes from 20 to 80 per cent. For everything beyond that, we switch between pure layers and mixed layers. That is how our gradients reach the pure colour at both ends.

Top and bottom faces need another trick, because from above you only see the upper pass. There, neighbouring lines change their colour at different places.

### See-through filaments

Filament is the plastic on the spool. Some filaments let more light through than others. This is given as the **transmission distance**, or **TD**, in millimetres. A higher number means more see-through.

If you mix a see-through yellow and a stronger cyan half and half, it does not look half and half. The cyan wins. With Snapmaker's values, 9.5 for yellow and 5.5 for cyan, the slicer now takes 63 per cent yellow for the middle of the gradient. The calculation is there since version 0.3.9. Whether it looks right still has to be judged on a print.

See-through walls cause a second problem: you can see what is behind them. The loose grid inside a model, which saves plastic, is called **infill**. On our first printed cubes it showed as darker spots on the walls, and the bottoms had wrong colours. So since 0.3.7 the inside follows the gradient too. On a printed cube, blue infill still showed through yellow walls. Since 0.3.9 the slicer gives a short note when that is likely.

Version 0.4.0 adds a stronger answer, as an experiment that is off by default: a **solid body inside**. It is a closed shape in one filament, for example white, with the colours around it on all sides. Then neither the infill nor the colour of the other side should shine through. It costs more colour changes, time and plastic.

## Two colours in every layer, and the infill

This is the heart of the improvement.

Every change of colour costs time. The printer parks one toolhead, takes the next, and cleans it on a small tower. So the order of work matters a lot.

Our test plate has six small cubes in three colours, 135 layers high. For each layer, the slicer used to work in **three rounds**:

1. the lower thin pass of the walls, in all three colours
2. the upper thin pass of the walls, in all three colours
3. the infill, in all three colours again

Each round needs two changes, because it starts with the colour that is already in use. Three rounds with two changes make **six changes per layer**.

But nothing in that layer lies on top of the upper pass. So it does not have to be finished before the infill starts. Now the second and third round are one: the printer takes a colour, prints its upper walls and its infill, and only then takes the next. Two rounds with two changes make **four changes per layer**.

### Did the fewer tool changes come from the infill change?

**Yes.** The drop came from printing the infill together with the upper pass of the same colour, in version 0.3.9. On the six cubes:

| | Before | After |
|---|---|---|
| Colour changes | 809 | 541 |
| Filament for the cleaning tower | 10.6 m | 7.2 m |
| Estimated print time | 6 h 41 min | 5 h 32 min |

The lines of the cubes stayed the same, only their order changed.

To be exact about it:

- **The numbers compare our own versions**, before and after this change. We have no count for the original slicer, so we cannot say "a third fewer than the original".
- **They come from slicing, not from a stopwatch.** The time is the slicer's own estimate, and it also contains the second change below.
- **Starting with the colour already in use is not our idea.** The original did that already. New is that two rounds became one.
- **A second change in 0.3.9 saved trips, not colour changes.** Each colour now finishes one cube before it goes to the next. Trips through open air fell from 5,465 to 3,508. The original needs only 2,283, so here we are still worse.
- **Another infill change went the other way.** When the infill began to follow the gradient in 0.3.7, the changes on these cubes went up a little, from 793 to 806.
- **Version 0.4.0 on the same cubes:** still 541 changes and the same tower, but 5 h 18 min instead of 5 h 32 min, because the ways are shorter.

### Three changes instead of four

In a layer with three colours, the upper round still has to come back to the colour it began with. If every gradient puts its filaments on top of each other in the same order, one more change can go. Version 0.5.0 has a switch for it, **"Fewer tool changes in gradients"**, off by default. On the six cubes: 408 changes instead of 541, and 4 h 48 min instead of 5 h 18 min. On the four Benchies: 723 instead of 926, and half an hour less. The price is a small mark that may show where the middle colour is pure. A print has to show whether it is visible.

### The four Benchies

The same project of four small boats in a rainbow gradient, sliced with two of our versions:

| | 0.3.5 | 0.4.0 |
|---|---|---|
| Colour changes | 1,366 | 926 |
| Plastic in the boats | 47.5 g | 47.4 g |
| Plastic in the cleaning tower | 43.7 g | 30.0 g |
| Estimated print time | 12 h 51 min | 9 h 40 min |

There is one risk. The infill of one colour can now be printed before the upper walls of the next. We have to look at prints to see whether infill colour gets into the walls.

## Small bumps where a colour starts and ends

When a nozzle starts or stops a line, it leaves a tiny bump. In a gradient, walls start and stop very often. On photos of our first cubes these bumps were visible, most of all on the cubes with a fast repeating gradient.

First we changed the normal wall settings one by one and measured the G-code. That did not help. But the G-code showed a real mistake: where one colour was pure, its wall was still cut into pieces. The nozzle stopped and started again with the same colour, for nothing.

Version 0.3.6 changed two things:

- **No needless stops.** If the colour stays the same, the wall goes on.
- **Hidden ends.** A model has an outer wall that you see and an inner wall behind it. Where the colour really changes, the nozzle now starts on the inner wall, moves out while it prints, and goes back in at the end. The bump should sit where nobody sees it.

On the six cubes, the stops on the visible wall fell from 16,248 to 1,012, compared with version 0.3.5. That is counted in the G-code. The six cubes printed with version 0.3.7 confirm it: on the sides there is barely any bulging, I can feel it a little but hardly see it, like a very light seam. See the [sides](prints/2026-12-24-cubes-side.jpg) and the [tops](prints/2026-12-24-cubes-top.jpg). Very short pieces, under about 3 mm, can hide only one of their two ends.

Version 0.4.0 goes one step further. The rest of the inner wall is printed directly before its outer wall and leads right to it. The nozzle does not pull back the filament and does not travel in between. Result on the six cubes: 11,444 stops with pulling back became 9,066, about a fifth less. All lines get the same amount of plastic as before.

## Tops and bottoms: a stack of see-through sheets

The tops of the printed cubes had random stripes and a crisscross of colours. The reason: a layer of 0.2 mm is see-through. You see the top layer and, through it, the layers below, whose lines run the other way.

Version 0.5.0 has a switch that plans the top layers **together**, off by default. The slicer calculates which colour you see when these sheets lie on each other, and chooses the filaments of all of them so that the result comes close to the gradient. In the calculated pictures the stripes and the crisscross become clean bands. The nozzle also pulls the filament back on the tops only 21 times instead of 432, so there should be fewer little drops. It is a calculation so far, not a print.

A second switch is for a top in another colour than the sides, like yellow over magenta. The solid layers below keep the yellow for as many layers as you set. By calculation, 8 layers make the magenta faint and 12 hide it.

## Bridges in one colour

A printer can lay a line across a gap, like a rope over a ditch, if both ends hold. This is a **bridge**. The Benchy has one over its front window. A gradient could change its colour in the middle of that rope. Then two loose ends would meet in the air and both fall down.

Since 0.5.0 a wall over open air is printed in **one colour, in one go, at the full height of the layer**, and it holds on to solid ground at both ends. In the four Benchies, 21 wall ends hung in the air before. Now there are none. If you look closely you can find the bridge as one thin line in a single colour.

## Cutting a painted model

A model is a skin of thousands of small triangles, and paint is stored on them. A cut makes new triangles, so all painting used to be lost. Since 0.5.0 every new triangle looks up which old triangle lay in the same place and takes over its paint: colours, supports, seams and fuzzy skin. The cut face itself stays unpainted.

The same trick works when a model is split, made simpler or replaced by a new file. It also makes a new tool possible, still an experiment and switched off: a pattern or a picture pressed into the surface as a real relief, without losing the colours.

## The prime tower

Next to a model in several colours stands a block that nobody ordered. This is the **prime tower**. A toolhead that has been waiting drips a little, and its first plastic does not flow evenly. So after each change it first prints a bit on the tower, and only then on the model.

The tower is expensive. Three small cubes in three colours needed 60 g for the tower and only 35 g for the cubes themselves, sliced with version 0.3.3.

What was improved:

- **Fewer changes need less tower.** That is the drop from 10.6 to 7.2 m of filament above.
- **The nozzle no longer dips into the fresh tower.** On the six cubes this happened 182 times with the original slicer, 97 times with 0.3.7 and not once with 0.3.9.
- **Shorter ways in 0.4.0.** After a change, the raised nozzle goes straight over the tower instead of around it. The object nearest to the tower is printed last. On the six cubes the extra way around the tower fell from 10.9 m to 1.6 m.

- **Low towers in 0.5.0.** With "No sparse layers" the tower only grows when it is needed. With a raft or a gradient the nozzle dipped into it, up to 0.85 mm. That is repaired.

There is also something you can save with settings alone. For four small boats, the well-known "Benchy" test model, less cleaning per change brought the tower from 42 g down to 22 g. That was only sliced. A print has to show whether the colours stay clean.

## Why 0.5.1 is faster

We recorded what the program does while it slices, in a picture called a **flame graph**: the wider a bar, the more time it takes. It showed three kinds of waste.

- **One worker, seven waiting.** A modern processor has several cores, but the gradients were planned by one of them. Now all cores share the work.
- **The same sum twice.** Four equal Benchies were checked four times for a good place for the seam. Now once.
- **Things nobody needs**, such as debug pictures and copies of tables the graphics card already had.

The plate with the four Benchies now takes 8 instead of nearly 17 seconds. The orders for the printer stayed the same: after every single change, about 110 projects were sliced again and compared line by line.

That comparison also found three old faults, which the original has as well: some supports and rafts came out differently by chance, now and then a tiny crumb of plastic was printed inside, and one special setting ("adaptive pressure advance") sometimes used a wrong value.

## What 145 difficult projects showed (0.5.2)

We then sliced 145 difficult projects with every version: tiny and huge models, up to 100 copies, every infill, supports, fuzzy skin, a ball with 2 million triangles.

- **Equal copies are cut into layers only once.** But the orders for the printer are written for every copy. That is why 100 Benchies took 40 seconds and one took less than 2. Much of that writing was repeated work. Now it is 20 seconds.
- **Many holes are harder than many triangles.** Every hole is a wall with its own start, on every layer. A flat plate with 256 holes took longer than the ball with 2 million triangles.
- **Some projects never finished.** With one seam setting the program ran in circles at walls that fold back on themselves. That is repaired. The original has this fault too.
- **Lightning infill came out differently every time.** Now it is always the same.

All 138 projects that every version can slice: 1877 seconds with 0.5.0, 1243 with 0.5.1, 997 with 0.5.2.

We also compared with the original Snapmaker Orca, on 641 projects: the middle value is a third less time (34 %), and none was slower. Then we let four other slicers do the same work. With several copies on the plate, Trolli Slicer was the fastest in all 96 combinations. With a single model it never was: there PrusaSlicer or Cura won. Why that is so is the next thing we look into.

## How we worked

1. **Print** something small, mostly cubes.
2. **Look** at it and take photos.
3. **Find the cause** in the G-code, not by guessing.
4. **Search other slicers** for a solution first, and use it if the licence allows it.
5. **Change** the program.
6. **Slice the same model before and after**, and let a script compare: colour changes, plastic per colour, stops on the wall, and whether the nozzle would hit something.
7. **Print again.**

Not every step was done for every version. Several versions were only sliced and measured. The table below says which.

Things we took back or got wrong:

- **The gradient brush of 0.2.0.** It painted many fixed in-between colours. It worked in the tests, but a real gradient is simpler and smoother, so it was replaced one version later.
- **Infill in one colour.** From 0.3.0 to 0.3.6 the inside took whichever colour was strongest at that height. On the photos it shone through as dark spots, and bottoms had the wrong colour. Version 0.3.7 changed that.
- **That fix caused a new fault.** Narrow places inside a model broke into very short pieces of different colours. Fixed in 0.3.8.
- **Extra pulling back of filament in the infill.** It was meant to stop strings inside the cubes. But strings inside do not matter, so it was taken out before 0.3.9 was finished.
- **The first idea for a solid inside.** It only changed the colour of the infill. It was replaced by a closed body with its own walls, top and bottom.
- **Slicing on the graphics card.** We looked into it and dropped it, because no existing code makes slicing faster.

## What is still open or unproven

- **The colours.** The correction for see-through filaments is calculated, not proven on a print. For Snapmaker's gray, even the maker gives two values, 8.8 and 6.5.
- **The tops.** Seen from above, the colours of the printed cubes mix in visible stripes, and the layer below shines through. The new planning of 0.5.0 looks much better in the calculation. It needs a print.
- **Strings on the outside**, because of the many trips through open air.
- **Very thin lines.** About 9 per cent of the printed length in the gradient cubes is only 0.04 mm high. Thicker might look cleaner, or coarser.
- **The solid body inside**, on a print. So far it was only sliced.
- **All new switches of 0.5.0**, on a print. They are off until then.
- **Other printers.** Only the Snapmaker U1 is really tested.
- **0.5.1 and 0.5.2**, on a print. The orders for the model are practically the same as in 0.5.0.
- **Windows.** The program was made for Linux. The Windows version is new and was only tested by a script.

## Which version brought what

"Sliced" means the G-code was made and measured. "Hidden screen" means the program was operated by a script on a screen that nobody sees. All versions are from December 2026.

| Version | What it brought | How it was checked |
|---|---|---|
| 0.1.0 to 0.1.3 | No login or cloud, one file per plate, direct upload, normal title bar | Hidden screen; three plates exported, the first one identical to a normal export |
| 0.1.4 | The printer's own web page, sending all plates, gradient visible on the model | Hidden screen with a simulated printer |
| 0.1.5 | The name Trolli Slicer, icon, own version number | Hidden screen with a simulated printer |
| 0.2.0 | Gradient brush (removed again in 0.3.0) | 10 automatic tests, five test parts sliced, hidden screen |
| 0.3.0 | One smooth gradient with pure ends, 2 to 4 colours | 31 automatic tests, 20 variants sliced and colour shares measured, hidden screen |
| 0.3.1 | Circular gradients, repeat in mm | 33 automatic tests, 14 variants sliced and measured |
| 0.3.2 | The gradient turns with the model | 36 automatic tests, 48 variants sliced and measured, hidden screen |
| 0.3.3 | Top and bottom faces show the gradient | 37 automatic tests, 52 variants sliced and measured, hidden screen |
| 0.3.4 | Every painted line has its own start and end | 39 automatic tests, sliced and measured, hidden screen; upload to the real U1 confirmed |
| 0.3.5 | Printer page no longer gray, print pictures show the gradient | 39 automatic tests, replay of the printer's page; cubes printed, photos showed bumps and wrong colours at the bottom |
| 0.3.6 | Far fewer stops on visible walls, larger mixing window | Six cubes, leaning cubes and four Benchys sliced against 0.3.5, hidden screen; no print result noted |
| 0.3.7 | The inside follows the gradient | Cubes sliced against 0.3.6, hidden screen; six cubes printed: sides clean with barely any bulging, tops striped, fine strings outside |
| 0.3.8 | Bambu Lab filaments, uploads that survive weak Wi-Fi | Benchy sliced; never installed on its own, its changes are part of 0.3.9 |
| 0.3.9 | Fewer colour changes, see-through values, gradients across flat faces, security fixes | 47 automatic tests, eight projects checked move by move, ten upload cases with a simulated printer, hidden screen; not printed when its changelog entry was written |
| 0.4.0 | Solid body inside (off by default), shorter ways, repaired profiles for other printers | 47 automatic tests, one independent check of all changes, 20 projects sliced and compared with 0.3.9, hidden screen; not printed when its changelog entry was written |
| 0.5.0 | Bridges in one colour, repaired low towers; as switches: cleaner tops, fewer colour changes, better seams and supports; painting survives a cut; first Windows version | 125 automatic tests, 33 slices checked move by move, compared with 0.4.0, independent checks of the finished program, Windows version tried on a rented computer; not printed when its changelog entry was written |
| 0.5.1 | Twice as fast on gradients, less memory, same G-code; supports, rafts and infill no longer depend on chance | 109 projects sliced with 0.5.0 and 0.5.1 and compared line by line, then a second time and on one core; 182 + 125 automatic tests, hidden screen; not printed when its changelog entry was written |
| 0.5.2 | No more endless slicing, lightning infill always the same, faster with many copies and holes | 145 difficult projects sliced twice and compared with 0.5.0 and 0.5.1, timed against the original, 182 automatic tests, hidden screen, Windows version tried on a rented computer; not printed when its changelog entry was written |

## Short answers to likely questions

**What is better than in the original?**
Gradients reach the pure colours, can have up to four colours, can repeat, turn with the model and show on the screen before slicing. The nozzle no longer dips into the tower. Files go straight to the printer, without an account.

**Is anything worse?**
Yes. Gradients make more trips through open air, which can leave strings. You cannot start a print from the slicer any more, on purpose. And only one printer is really tested.

**Did you write all this yourself?**
No. Almost all of it is the work of others: Slic3r, PrusaSlicer, Bambu Studio, OrcaSlicer and Snapmaker Orca. They are open source, which means that everybody may read, change and share the code. Some improvements and ideas come from other forks, such as OrcaSlicer-FullSpectrum and EdgeSlicer, and from a project called Kromacut. The changes here were made with an AI assistant, which wrote the code. I said what I wanted, had ideas of my own, printed the tests and judged the results. The hidden wall ends, for example, were my idea.

**Are you allowed to do that?**
Yes. The licence, AGPL-3.0, allows changes. Whoever passes the program on has to pass on the source code under the same licence.

**Why does a print take so long?**
Because of the colour changes. A plain cube needs none. Our six cubes in three colours need 541, and after each one the new head is cleaned on the tower. The slicer estimates five and a half hours for them.

**Can I have it?**
Yes, from the releases page of the project on GitHub, for Linux and Windows. It is a hobby project, tested on one printer, so stay next to your printer the first time. 1.0 will be the version that counts as finished.
