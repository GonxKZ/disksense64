# modules/frontend

Transitional home for GUI-facing abstractions. Over the next iterations this
module will absorb Qt widgets, presenters and the view models currently living
under `apps/DiskSense.Gui`. The goals:

- Provide a clean API surface (`include/modules/frontend/`) that the GUI app can
  consume without rummaging through legacy paths.
- Group reusable widgets/components so the CLI or future tools can reuse UI
  primitives (e.g. report renderers) without linking the entire application.
- Decouple business logic from Qt by introducing presenters/services that rely
  on lower `modules::*` layers only through defined interfaces.

Current contents:

- `widgets/treemap_widget.*`: interactive treemap viewer migrated from the
  legacy GUI component tree.
- `widgets/results_display.*`: unified log/progress pane shared by several
  workflows.
- `widgets/visualization_widget.*`: 2D/3D treemap helpers and simple chart
  wrappers consuming `core/gfx/charts` data structures.
- `widgets/sunburst_widget.*`: lightweight sunburst view for hierarchical size
  breakdowns.
- `services/service_registry.*`: registry and abstract interfaces for scan
  status, report launching and automation orchestration.

Implementation coverage will continue growing as we move additional widgets and
introduce presenters/view models backed by these service interfaces.
