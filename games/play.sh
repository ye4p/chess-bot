../cutechess/build/cutechess-cli \
  -engine cmd=../v2/a.out proto=uci name=v2 \
  -engine cmd=../v3/engine proto=uci name=v3 \
  -each tc=0.1 \
  -games 1 \
  -rounds 5 \
  -repeat \
  -concurrency 1 \
  -pgnout results.pgn \
  -debug all