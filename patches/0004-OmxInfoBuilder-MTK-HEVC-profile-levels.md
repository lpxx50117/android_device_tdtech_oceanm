# OmxInfoBuilder: MTK HEVC/AVC profile-level supplement

## Symptom
Cloud game: `startGameError:code:-1025, msg:codec for 2 not found or stream size exceeds limit, available decoders: 1`
(`2` = HEVC; UI: 当前画面渲染失败)

## Cause
`MtkV4L2Device::getVideoProfileLevel` ioctl fails (`Invalid argument`).
OMX then only exposes Main/Level1 → Java `VideoCapabilities` max ≈536×536.
Stream 640×400 fails `areSizeAndRateSupported`; SDK sees only H.264 HW.

## Fix
`frameworks/av/media/libstagefright/OmxInfoBuilder.cpp` — after ACodec
`queryCapabilities`, add Level 5.1/5.2 for `OMX.MTK.VIDEO.DECODER.*`
HEVC/AVC/VP9.

## Verify
```
# with vpud running, after rebuild+flash libstagefright / media restart:
CLASSPATH=... McProbe → HEVC 1280x720@true
```
