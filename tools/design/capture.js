.pragma library
// The whole shot of an item, in real pixels, through QtTest's grabImage.
//
// In software (QT_QPA_PLATFORM=offscreen) with QT_SCALE_FACTOR=2, grabImage
// crops the doubled window by the item's logical measures and returns only
// the top-left quarter: the window image arrives without the pixel ratio.
// Measured on a 200 × 100 rectangle with a square in the bottom corner:
// 200 × 100 and without the square in software; 400 × 200 and with it on the
// GPU (xcb on Xvfb). Until 2026-12-02, the capsule lab and the components lab
// came out that way in the portrait in software at scale 2, before and after.
//
// When the size does not match, it photographs `frame`, an empty Item at the
// same origin as the item, with position and size already multiplied by the
// ratio: the logical crop now covers the whole item in the doubled image.
function whole(test, item, frame, dpr) {
    const img = test.grabImage(item)
    if (img.width === Math.round(item.width * dpr))
        return img
    frame.x = item.x * dpr
    frame.y = item.y * dpr
    frame.width = item.width * dpr
    frame.height = item.height * dpr
    return test.grabImage(frame)
}
