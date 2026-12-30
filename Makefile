#
# Copyright 2013 Yegor Bugayenko
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

all: reserve cpplint cppcheck

reserve: reserve.cpp
	gcc -o reserve reserve.cpp

test: reserve-test
	./reserve-test available
	./reserve-test occupied
	./reserve-test exhausted
	./reserve-test zero
	./reserve-test traversal
	./reserve-test fallback

reserve-test: reserve.cpp reserve-test.cpp
	gcc -o reserve-test reserve-test.cpp

cpplint: reserve.cpp target
	wget -N http://google-styleguide.googlecode.com/svn/trunk/cpplint/cpplint.py -O target/cpplint.py
	python target/cpplint.py --filter=-runtime/threadsafe_fn reserve.cpp

cppcheck: reserve.cpp
	cppcheck . --suppress=missingIncludeSystem --std=posix --enable=all

target:
	mkdir target

clean:
	rm -f reserve reserve-test
	rm -f cpplint.py

