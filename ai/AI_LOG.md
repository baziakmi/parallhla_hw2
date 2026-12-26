# Dialogs with AI assistants

The README asks for every prompt and every answer of every assistant used.

- `claude-dialog.md` -- the whole dialog with Claude (from Settings > Privacy >
  Export data, converted to text).
- `tutor-prompt.txt` -- the instructions I gave Claude at the start
  (tutor / pair programmer, phase by phase).
- `files/` -- files I attached to the dialog (e.g. `knnio.h`), since the
  export does not include uploaded files.
  
  From Phase 1 on I changed rule 3 of my prompt: Claude wrote the code, and I reviewed it, ran it on Aristotle and checked the results (the checks, the planted bugs, and the mistakes listed above).

## What the AI got wrong, and how it was caught (see also the report)

1. Told me the bug pattern `i < m-1` appeared in 4 places of my pseudocode;
   it was 6.
2. Its `knn_finalize` added +1 to the indices for MATLAB, but `write_knn`
   (knnio.h) already does: every index in the file would have been +2.
   Caught when I sent knnio.h.
3. Its first check inside `knn.c` (-v) compared only distances: a wrong
   block-owner formula passed it (right distances, wrong indices). Found by
   planting that bug on purpose; the check now also recomputes the true
   distance of every reported index.
