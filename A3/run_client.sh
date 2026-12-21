clear

export SERVER_ADDRESS=ubuserver
fusermount -u /tmp/$USER/mount

export CACHE_INTERVAL_SEC=5
mkdir -p /tmp/$USER/cache /tmp/$USER/mount


# trap handleInt SIGINT

# function handleInt {
# echo "Interrupted..."
# kill $$
# exit
# }

./watdfs_client -s -f -o direct_io /tmp/$USER/cache /tmp/$USER/mount #| tee -i client.log &

# while true
# do
# sleep 1
# done


