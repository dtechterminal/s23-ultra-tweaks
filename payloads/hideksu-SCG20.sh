# hideksu for SCG20KDU1FZIF: its stock services.jar with src/hideksu/H.smali hooked in (tools/hideksupatch.sh)
PAYLOAD=hideksu-5b54ddd2-3.tar.gz
KEY=hideksu:5b54ddd210dd68cc95f9602b8fddd981
INPUTS="SCG20/services.jar"
build() {
  tools/hideksupatch.sh "$IN/SCG20/services.jar" "$W/hk"
  tar -xzf "$W"/hk/hideksu-*.tar.gz -C "$OUT"
}
