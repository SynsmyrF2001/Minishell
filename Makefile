.PHONY: all shell threadpool clean

all: shell threadpool

shell:
	$(MAKE) -C shell

threadpool:
	$(MAKE) -C threadpool

clean:
	$(MAKE) -C shell clean
	$(MAKE) -C threadpool clean
