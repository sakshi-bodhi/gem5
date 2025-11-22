exe=tests/loads/ldn5000
mTExe=tests/threads

compile:
	scons build/X86/gem5.opt --default=X86 PROTOCOL=MESI_Three_Level SLICC_HTML=True -j6
	
run8: 
	build/X86_MESI_Three_Level/gem5.opt configs/example/se.py --ruby --cmd="${exe};${exe};${exe};${exe};${exe};${exe};${exe};${exe}" \
	--cpu-type=DerivO3CPU --num-l2caches=8 --l0i_size=16kB --l0d_size=16kB --l1d_size=256kB \
	--l2_size=1MB --num-dirs=1 --num-cpus=8 --mem-size=2056MB --network=garnet > check.txt
	
runMultiThread:
	build/X86_MESI_Three_Level/gem5.opt configs/example/se.py --ruby \
	--cmd="${mTExe}" \
	--cpu-type=DerivO3CPU --num-l2caches=8 --l0i_size=16kB --l0d_size=16kB --l1d_size=256kB \
	--l2_size=8MB --num-dirs=1 --num-cpus=8 --mem-size=8192MB --topology=Mesh1Dir --network=garnet > check.txt
