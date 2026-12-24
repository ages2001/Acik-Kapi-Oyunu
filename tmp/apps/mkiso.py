import pycdlib
iso=pycdlib.PyCdlib(); iso.new(joliet=3,rock_ridge='1.09',vol_ident='TESTISO')
iso.add_file('/tmp/apps/img/iso/README.TXT','/README.TXT;1',rr_name='README.TXT',joliet_path='/readme from the test iso.txt')
iso.add_directory('/DOCS',rr_name='DOCS',joliet_path='/Documents'); iso.add_file('/tmp/apps/img/PIC.GIF','/DOCS/PIC.GIF;1',rr_name='PIC.GIF',joliet_path='/Documents/a picture.gif')
iso.write('/tmp/apps/img/TEST.ISO'); iso.close()
