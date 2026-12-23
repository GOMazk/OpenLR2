# New Command(.lr2skin)
Legacy LR2 command documentation.

[English](https://lr2skinhelp.vercel.app/) [日本語](https://right-stick.sub.jp/lr2skinhelp.html)
## `#INFORMATION`
`#INFORMATION` now can declare it's own size.

```
//before
#INFORMATION,{type},{title},{maker},{thumbnail},
//after
#INFORMATION,{type},{title},{maker},{thumbnail},{width},{height}
```

## `#RESOLUTION` (From Beatoraja)
* 251126

```csv
#RESOLUTION,0 //SD 480p
#RESOLUTION,1 //HD 720p
#RESOLUTION,2 //FULLHD 1080p
#RESOLUTION,3 //ULTRAHD 2160p
```

## `#SRC_IMAGE`
### gr:`106`
Used in SkinSelect

## dst_option

### `270` (OpenLR2 lift)
* 260807

Also active while Start/Select is held and lift is on (same timing as Sudden+ value display). Shows the lift value HUD when lift is enabled.

### `274`
* 260817

is 1P lanecover enabled

### `275`
* 260817

is 2P lanecover enabled

### `626`

Imported score displayed

## bargraph_type
### `48` (from LR2 with Fast/Slow)
* 260624

1P Slow count %
### `49` (from LR2 with Fast/Slow)
* 260624

1P Fast count %
### `58` (from LR2 with Fast/Slow)
* 260624

2P Slow count %
### `59` (from LR2 with Fast/Slow)
* 260624

2P Fast count %

## num
### `201` (from LR2 with Fast/Slow)
1P hit offset (ms)

### `210` (from LR2 with Fast/Slow)
1P FAST/SLOW

### `211` (from LR2 with Fast/Slow)
2P FAST/SLOW

### `212` (from LR2 with Fast/Slow)
Fast count

### `213` (from LR2 with Fast/Slow)
2P hit offset (ms)

### `214` (from LR2 with Fast/Slow)
Slow count

### `216` (from LR2 with Fast/Slow)
Combo Breaks

### `217` (from LR2 with Fast/Slow)
Remaining notes

### `218` (from LR2 with Fast/Slow)
Running notes

### `234` (beatoraja)
* REPLACEME after v261222
Fractional part of percentage of fail clears

### `235` (beatoraja)
* REPLACEME after v261222
Fractional part of percentage of easy clears

### `236` (beatoraja)
* REPLACEME after v261222
Fractional part of percentage of groove clears

### `237` (beatoraja)
* REPLACEME after v261222
Fractional part of percentage of hard clears

### `238` (beatoraja)
* REPLACEME after v261222
Fractional part of percentage of full combo clears

### `241` (beatoraja)
* REPLACEME after v261222
Fractional part of chart IR clear rate

### `295` (from LR2OOL)
* 251128

1P random pattern

### `301` (from LR2HelperG and LR2 with Fast/Slow)
* 261222

.bms #TOTAL

### `405` (from LR2OOL)
* REPLACEME after v261222
Fractional part of PGREAT percentage

### `407` (from LR2OOL)
* REPLACEME after v261222
Fractional part of GREAT percentage

### `409` (from LR2OOL)
* REPLACEME after v261222
Fractional part of GOOD percentage

### `411` (from LR2OOL)
* REPLACEME after v261222
Fractional part of BAD percentage

### `413` (from LR2OOL)
* REPLACEME after v261222
Fractional part of POOR percentage

### `418` (from LR2OOL)
* 251128

2P random pattern

### `421` (OpenLR2 lift)
* 260807

1P lift value (0–100). Drawn only when lift is on.

### `422` (OpenLR2 lift)
* 260807

2P lift value (0–100). Drawn only when lift is on.

### `429` (from LR2OOL)
* REPLACEME after v261222
Fractional part of exscore rate

### `430` (from LR2OOL)
* REPLACEME after v261222
Fractional part of rival exscore rate

## slider_type
### `27` (OpenLR2 lift)
* 260807

1P lift cover / range. `op2` is lane height used for note offset. Active only when lift is on.

### `28` (OpenLR2 lift)
* 260807

2P lift cover / range. `op2` is lane height used for note offset. Active only when lift is on.

## button_type
### `55` (div:`5`)
* 251128
Main BPM

### `331` (div:`2`)
* 260807

Lift ON/OFF (song select). Same 0/1 pattern as Sudden+ shutter (`46`).

### `400` (div:`3`)
* 260710
scaling filter

### `401` (div:`2`)
* 260710
stretch

### `402`
* 261101
Analog input mode for the currently selected input.
See text 302.

### `410`
* REPLACEME after v261222
Switch to next/previous display CustomIR.
See text 310.

## text_st
### type:`74`, div:`5`
* 251128
Main BPM

### type:`300`, div:`3`
* 260710
scaling filter

### type:`301`, div:`2`
* 260710
stretch

### type:`302`
* 260807

Lift ON/OFF label text (song select).

Analog input for the currently selected input, see button 402 (key config).

### type:`310`
* 261101

Display CustomIR.
See button 410.
