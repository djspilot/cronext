# cronext

A fast Python C extension module for calculating the next scheduled datetime from a cron expression.

## Installation

```bash
git clone https://github.com/YOUR_USERNAME/cronext.git
cd cronext
pip install .
```

Or build in-place for development:

```bash
python setup.py build_ext --inplace
```

## Usage

```python
from datetime import datetime
import cronext

# Get the next scheduled datetime
next_dt = cronext.get_next_datetime("0 9 * * 1-5", datetime.now())
print(next_dt)  # Next weekday at 9:00
```

## Cron Expression Format

The module supports standard 5-field cron expressions:

```
┌───────────── minute (0-59)
│ ┌───────────── hour (0-23)
│ │ ┌───────────── day of month (1-31)
│ │ │ ┌───────────── month (1-12)
│ │ │ │ ┌───────────── day of week (0-6, Sunday=0)
│ │ │ │ │
* * * * *
```

### Supported Syntax

| Syntax | Description | Example |
|--------|-------------|---------|
| `*` | Any value | `* * * * *` (every minute) |
| `5` | Specific value | `5 * * * *` (minute 5) |
| `1-5` | Range | `* * * * 1-5` (Monday-Friday) |
| `*/15` | Step | `*/15 * * * *` (every 15 minutes) |
| `1,15` | List | `0 0 1,15 * *` (1st and 15th) |
| `1-5/2` | Range with step | `0 9-17/2 * * *` (9,11,13,15,17) |

## Examples

```python
from datetime import datetime
import cronext

now = datetime(2024, 1, 1, 8, 0)

# Every minute
cronext.get_next_datetime("* * * * *", now)
# -> datetime(2024, 1, 1, 8, 1)

# Every day at 9:00
cronext.get_next_datetime("0 9 * * *", now)
# -> datetime(2024, 1, 1, 9, 0)

# Every 15 minutes
cronext.get_next_datetime("*/15 * * * *", now)
# -> datetime(2024, 1, 1, 8, 15)

# Weekdays at 9:00
cronext.get_next_datetime("0 9 * * 1-5", now)
# -> datetime(2024, 1, 1, 9, 0)

# First day of every month at midnight
cronext.get_next_datetime("0 0 1 * *", now)
# -> datetime(2024, 2, 1, 0, 0)
```

## API

### `get_next_datetime(cron_expr, dt)`

Calculate the next scheduled datetime after the given datetime.

**Parameters:**
- `cron_expr` (str): A cron expression with 5 fields
- `dt` (datetime): The reference datetime to start from

**Returns:**
- `datetime`: The next scheduled datetime

**Raises:**
- `ValueError`: If the cron expression is invalid
- `TypeError`: If `dt` is not a datetime object

## Performance

As a C extension, `cronext` is significantly faster than pure Python implementations:

```python
import timeit
from datetime import datetime
import cronext

dt = datetime.now()
timeit.timeit(lambda: cronext.get_next_datetime("*/15 9-17 * * 1-5", dt), number=100000)
# Typically completes in < 0.5 seconds for 100k iterations
```

## Running Tests

```bash
python test_cronext.py
```

## License

MIT
