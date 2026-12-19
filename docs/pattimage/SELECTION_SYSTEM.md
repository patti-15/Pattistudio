# Document selection

L mode coverage is independent of layer alpha. Ctrl-click samples the transformed,
masked source without effects. Shift adds, Alt subtracts, both intersect. OpenCV
dilation and erosion use an elliptical kernel, feather uses a Gaussian filter.
Deleting multiplies alpha by inverse coverage mapped back through rotation, scale
and flips. Text uses a mask. A raster layer and its duplicate retain independent edits.
[Required example](THUMBNAIL_WORKFLOW.md).
