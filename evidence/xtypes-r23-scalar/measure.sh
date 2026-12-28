set -eu
for i in 7 8 9 10 11 12;do
  order='base candidate'
  if [ $((i%2)) = 0 ];then order='candidate base';fi
  for m in $order;do taskset -c 2 out/$m >out/$m-$i.csv;done
done
