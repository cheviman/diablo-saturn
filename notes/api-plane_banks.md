## Public types

| Line | Declaration | Purpose / precondition |
|------|-------------|------------------------|
| 58–71 | `typedef enum plane_banks_colours { … } plane_banks_colours_t;` | Colour-count options for a screen's character or bit-map data. |
| 74–106 | `typedef struct plane_banks_screen { … } plane_banks_screen_t;` | Describes one normal scroll screen (NBG0–NBG3). |
| 112–139 | `typedef struct plane_banks_screens { … } plane_banks_screens_t;` | A full set of four screens plus timing and reservation info. |
| 145–158 | `typedef struct plane_banks_plan { … } plane_banks_plan_t;` | Output: chosen banks and cycle-pattern words. |
| 161–180 | `typedef enum plane_banks_lack { … } plane_banks_lack_t;` | Reason codes explaining why a plan could not be made. |
| 183–190 | `typedef struct plane_banks_fail { … } plane_banks_fail_t;` | The fault kind and which screen or bank it concerns. |

## Public functions

| Line | Declaration | Purpose / precondition |
|------|-------------|------------------------|
| 213–214 | `extern plane_banks_fail_t plane_banks_work_out(const plane_banks_screens_t *screens, plane_banks_plan_t *plan);` | Works out a plan without touching hardware; call with a fully filled `screens` struct. |
| 230 | `extern bool plane_banks_check(const plane_banks_screens_t *screens, const plane_banks_plan_t *plan);` | Validates an existing plan against the screens; call after obtaining a plan. |
| 252 | `extern plane_banks_fail_t plane_banks_set(const plane_banks_screens_t *screens, plane_banks_plan_t *plan);` | Works out the plan *and* writes cycle patterns to VDP2 registers; call after VDP2 is initialised. |
| 266 | `extern uint32_t plane_banks_kept(uint8_t bank, uint32_t reserved);` | Returns the larger of the program's reserved bytes and dbgio's bytes for a bank; callable at any time. |

## Minimal example

```c
#include <layer2d/plane_banks.h>

plane_banks_screens_t screens = { 0 };
plane_banks_plan_t plan;

/* NBG0: 256-colour cell plane, 640 dots, no reduction, no VCS. */
screens.nbg[0].on       = true;
screens.nbg[0].bitmap   = false;
screens.nbg[0].colours  = PLANE_BANKS_COLOURS_256;
screens.nbg[0].reduction = 1;
screens.nbg[0].vcs      = false;
screens.nbg[0].pn_size  = 0x2000;
screens.nbg[0].cg_size  = 0x2000;
screens.nbg[0].pn_bank  = PLANE_BANKS_ANY;
screens.nbg[0].cg_bank  = PLANE_BANKS_ANY;

/* NBG1: same. */
screens.nbg[1].on       = true;
screens.nbg[1].bitmap   = false;
screens.nbg[1].colours  = PLANE_BANKS_COLOURS_256;
screens.nbg[1].reduction = 1;
screens.nbg[1].vcs      = false;
screens.nbg[1].pn_size  = 0x2000;
screens.nbg[1].cg_size  = 0x2000;
screens.nbg[1].pn_bank  = PLANE_BANKS_ANY;
screens.nbg[1].cg_bank  = PLANE_BANKS_ANY;

screens.hires    = false;
screens.vcs_size = 0;
screens.vcs_bank = PLANE_BANKS_NONE;
screens.cpu_banks = 0;
screens.dbgio   = false;

plane_banks_fail_t fail = plane_banks_work_out(&screens, &plan);
if (fail.lack == PLANE_BANKS_FED) {
	/* plan.pn_bank[0..3], plan.cg_bank[0..3], plan.cycp are filled */
}
```