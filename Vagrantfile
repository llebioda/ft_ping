VM_NAME = "ft-ping"

Vagrant.configure("2") do |config|
    config.vm.box = "ubuntu/jammy64"
    config.vm.hostname = VM_NAME
    config.vm.define VM_NAME

    config.vm.provider "virtualbox" do |vb|
        vb.name = VM_NAME
        vb.memory = 1024
    end

    config.vm.provision "shell", inline: <<-SHELL
        apt-get update -y
        apt-get upgrade -y
        apt-get install -y \
            clang \
            make \
            inetutils-ping \
            net-tools
        sysctl -w net.ipv4.ping_group_range="0 2147483647"
        #tc qdisc add dev lo root netem delay 1000ms
        cat << EOF >> /home/vagrant/.bashrc
cd /vagrant
EOF
    SHELL
end
