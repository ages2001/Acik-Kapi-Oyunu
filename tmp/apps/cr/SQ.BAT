@echo off
A:\SETDW "SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management" PagedPoolQuota 64 > A:\S1.TXT
A:\SETDW "SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management" NonPagedPoolQuota 32 > A:\S2.TXT
