from setuptools import setup, Extension

cronext_module = Extension(
    'cronext',
    sources=['cronext.c'],
    extra_compile_args=['-O3'],
)

setup(
    name='cronext',
    version='1.0.0',
    description='A fast C extension for calculating the next scheduled datetime from a cron expression',
    author='sandertool2',
    ext_modules=[cronext_module],
    python_requires='>=3.7',
)
