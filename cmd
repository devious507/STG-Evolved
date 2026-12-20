/opt/homebrew/opt/net-snmp/bin/snmpbulkwalk -v 2c -c 'COMMUNITY' -On -r 0 -t 3 IPADDR .1.3.6.1.2.1.2.2.1.2 > log.txt
/opt/homebrew/opt/net-snmp/bin/snmpbulkwalk -v 2c -c 'public2' -On -r 0 -t 3 10.1.1.1 .1.3.6.1.2.1.2.2.1.2 > log.txt
