# Future features

Status: candidates outside the approved initial-release scope. Promote an item only after requirements, design, test strategy and independent design review are complete.

## Configurable graph timeframes

Future releases may let a user choose the graph and statistics timeframe. Initial candidate presets are 5 minutes, 10 minutes, 15 minutes, 1 hour and 24 hours, with an arbitrary user-selected duration up to 30 days.

The chosen timeframe should apply consistently to the visible graph and to the labeled current, average and maximum statistics. Valid zero values remain included; missing, invalid, reset and initial-baseline samples remain excluded.

Before this feature is approved for implementation, define and review:

- Sample-retention and decimation rules that keep memory bounded at every supported polling interval, including 100 ms.
- Whether longer views preserve every sample or use explicitly documented aggregation buckets, without hiding invalid-sample gaps.
- The correct statistics definition for long timeframes, including whether averages become time-weighted.
- The profile format and migration behavior for the selected timeframe.
- Rendering, resize and performance budgets for the `QPainter` graph.
- Boundary tests for 5 minutes, 24 hours, 30 days, invalid samples and changes to polling interval or selected timeframe.
