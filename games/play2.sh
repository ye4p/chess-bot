../cutechess/build/cutechess-cli \
  -engine cmd=../v3/engine1 proto=uci name=single_thread \
  -engine cmd=../v3/engine12 proto=uci name=twelve_threads \
  -each tc=10 \
  -games 1 \
  -rounds 5 \
  -repeat \
  -concurrency 1 \
  -pgnout results.pgn \
  -debug all
