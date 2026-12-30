# modules/frontend

The widgets that several screens of the window share. They know nothing of the scans, the index or the settings: what
they show is given to them, and what the person does comes out as a signal. The screens are in `apps/DiskSense.Gui`.

- `text.h`: how the name of a file and a size are written everywhere. The name of a file goes through `printable()`
  before it is shown, because anybody can put a line break or an order to the screen in it.
- `widgets/folder_picker.*`: a folder that is written by hand or chosen in a dialog.
- `widgets/progress_row.*`: one line that says how some work goes, with a button to cancel it.
- `widgets/results_display.*`: that line over a panel of messages.
- `widgets/wrapped_label.*`: a text that may be long, such as one with a path, without widening the window.
- `widgets/chart_widget.*`: bars, pie or line over the data of `core/gfx/charts`.
- `widgets/sunburst_widget.*`: what each folder inside another one takes up, in rings.
- `widgets/treemap_widget.*`: the files as rectangles, over the layout of `core/gfx/treemap`.
- `frontend_es.ts`: the texts of all of them in Spanish.

Their tests are in `tests/unit/frontend`.
