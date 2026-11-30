# test command

ping 192.168.159.133
curl -v http://192.168.159.133:1234
echo "johnbeauty" | nc -u 192.168.159.133 5678

make compdb && make ARCH=arm64 compdb && make -C jlcy compdb
 