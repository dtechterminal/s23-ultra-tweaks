# chargewatts for SCG20KDU1FZIF: the patched SystemUI.apk's tail and one tail per AOD build it can run, the firmware's
# own and the Galaxy Store update (tools/chargewatts/build.sh; the phone rebuilds each from its stock APK)
PAYLOAD=chargewatts-SCG20KDU1FZIF.tar.gz
KEY=chargewatts:074f18ec55631181ea27f58ad3adc546
INPUTS="SCG20/SystemUI.apk SCG20/AODService_v80.apk store/AODService-8.9.67.3.apk"
build() {
  tools/chargewatts/build.sh systemui "$IN/SCG20/SystemUI.apk" "$W/sysui"
  cp "$W/sysui/SystemUI.tail" "$OUT/"
  for a in SCG20/AODService_v80.apk store/AODService-8.9.67.3.apk; do
    rm -rf "$W/aod"; tools/chargewatts/build.sh aod "$IN/$a" "$W/aod"
    cp "$W"/aod/AOD-*.tail "$OUT/"   # build.sh names it by the patched APK's md5
  done
}
