../cutechess/build/cutechess-cli \
  -engine cmd=../v2/a.out proto=uci name=v2 \
  -engine cmd=../v3/engine proto=uci name=v3 \
  -each tc=0.1 \
  -games 2 \
  -rounds 150 \
  -repeat \
  -concurrency 8 \
  -pgnout results.pgn