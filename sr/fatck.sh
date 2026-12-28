# fatck.sh IMG [fix] : check the FAT partition at sector 63 of a switched-off test disk (fix: repair it)
I=$1; T=/dev/shm/fatck.$$; L=$(python3 -I -c "import struct,sys;b=open(sys.argv[1],'rb').read(512);print(struct.unpack_from('<I',b,446+12)[0])" $I)
dd if=$I of=$T bs=512 skip=63 count=$L status=none
if [ "$2" = fix ]; then fsck.vfat -a -w $T | tail -15; dd if=$T of=$I bs=512 seek=63 conv=notrunc status=none; else fsck.vfat -n $T | tail -25; fi; rm -f $T
