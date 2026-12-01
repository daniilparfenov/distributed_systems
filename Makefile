.PHONY: all mandelbrot clean

all: mandelbrot n_body my_rwlock pi_calculation

mandelbrot:
	@echo "Building Mandelbrot..."
	$(MAKE) -C hw1/1_mandelbrot

n_body:
	@echo "Building N-body..."
	$(MAKE) -C hw1/2_nbody

my_rwlock:
	@echo "Building my_rwlock..."
	$(MAKE) -C hw1/3_my_rwlock

pi_calculation:
	@echo "Building pi_calculation..."
	$(MAKE) -C hw2/1_pi_calculation

convex_hull_computing:
	@echo "Building convex_hull_computing..."
	$(MAKE) -C hw2/2_convex_hull_computing

dirichlet:
	@echo "Building dirichlet..."
	$(MAKE) -C hw2/3_dirichlet_problem

clean:
	@echo "Cleaning up..."
	@rm -rf build
	$(MAKE) -C hw1/1_mandelbrot clean
	$(MAKE) -C hw1/2_nbody clean
	$(MAKE) -C hw1/3_my_rwlock clean
	$(MAKE) -C hw2/1_pi_calculation clean
	$(MAKE) -C hw2/2_convex_hull_computing clean
	$(MAKE) -C hw2/3_dirichlet_problem clean
